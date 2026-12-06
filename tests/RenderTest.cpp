// Offline render & sanity test for Drumalog.
//   DrumalogRenderTest [outputDir]
// * renders every voice (all models) to WAV and prints peak / RMS / brightness
// * plays every factory kit with every factory pattern and checks for NaN / overs
// * measures CPU load relative to real time
// * round-trips the plugin state
// * renders the editor to a PNG snapshot
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace dl;

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;
int failures = 0;

void check (bool ok, const juce::String& what)
{
    if (! ok) { ++failures; std::cout << "  FAIL: " << what << std::endl; }
}

void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (auto* w = wav.createWriterFor (os.get(), kRate, (unsigned) b.getNumChannels(), 24, {}, 0))
    {
        os.release();
        std::unique_ptr<juce::AudioFormatWriter> writer (w);
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
}

struct Stats { float peak = 0, rms = 0; double zcr = 0; bool finite = true; };

Stats analyse (const juce::AudioBuffer<float>& b)
{
    Stats s;
    double sum = 0; int crossings = 0;
    const float* d = b.getReadPointer (0);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float x = d[i];
        if (! std::isfinite (x)) s.finite = false;
        s.peak = std::max (s.peak, std::abs (x));
        sum += (double) x * x;
        if (i > 0 && ((d[i - 1] < 0) != (x < 0))) ++crossings;
    }
    s.rms = (float) std::sqrt (sum / std::max (1, b.getNumSamples()));
    s.zcr = crossings * kRate / (2.0 * std::max (1, b.getNumSamples()));
    return s;
}

void setParam (DrumalogProcessor& p, const juce::String& id, float value)
{
    if (auto* prm = p.state.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

juce::AudioBuffer<float> run (DrumalogProcessor& p, int numSamples, std::function<void (juce::MidiBuffer&, int)> midiAt = {})
{
    juce::AudioBuffer<float> out (2, numSamples);
    juce::AudioBuffer<float> block (2 * (1 + kNumAuxOuts), kBlock);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < numSamples; pos += kBlock)
    {
        const int n = std::min (kBlock, numSamples - pos);
        block.setSize (block.getNumChannels(), n, false, false, true);
        midi.clear();
        if (midiAt) midiAt (midi, pos);
        p.processBlock (block, midi);
        out.copyFrom (0, pos, block, 0, 0, n);
        out.copyFrom (1, pos, block, 1, 0, n);
    }
    return out;
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                       : juce::File::getCurrentWorkingDirectory().getChildFile ("render-out");
    outDir.createDirectory();

    auto proc = std::make_unique<DrumalogProcessor>();
    proc->setPlayConfigDetails (0, 2, kRate, kBlock);
    proc->prepareToPlay (kRate, kBlock);

    // ---- 1. single voices, every model -----------------------------------------
    std::cout << "== Voices (Init kit) ==" << std::endl;
    setParam (*proc, ids::revReturn, 0.0f);
    setParam (*proc, ids::dlyReturn, 0.0f);
    for (int v = 0; v < kNumVoices; ++v)
    {
        const auto& info = voiceInfo (v);
        for (int m = 0; m < info.models.size(); ++m)
        {
            setParam (*proc, vpid (v, ids::model), (float) m);
            auto buf = run (*proc, (int) kRate * 2, [&] (juce::MidiBuffer& mb, int pos)
            {
                if (pos == 0) mb.addEvent (juce::MidiMessage::noteOn (10, info.midiNote, (juce::uint8) 120), 0);
            });
            auto s = analyse (buf);
            std::cout << "  " << juce::String (info.name).paddedRight (' ', 11) << " " << info.models[m].paddedRight (' ', 9)
                      << " peak " << juce::String (juce::Decibels::gainToDecibels (s.peak), 1).paddedLeft (' ', 6) << " dB"
                      << "  rms " << juce::String (juce::Decibels::gainToDecibels (s.rms), 1).paddedLeft (' ', 6) << " dB"
                      << "  ~" << juce::String ((int) s.zcr).paddedLeft (' ', 5) << " Hz" << std::endl;
            check (s.finite, info.name + juce::String (" produced NaN/Inf"));
            check (s.peak > 0.01f, info.name + juce::String (" is silent"));
            check (s.peak <= 1.0001f, info.name + juce::String (" exceeds 0 dBFS"));
            writeWav (outDir.getChildFile (juce::String (v).paddedLeft ('0', 2) + "_" + juce::String (info.shortName) + "_" + info.models[m] + ".wav"), buf);
        }
        setParam (*proc, vpid (v, ids::model), (float) info.def.model);
    }

    // ---- 1b. kit kicks: punch / sweep profile of every factory kit's kick --------
    std::cout << "== Kit kicks (peak10 = loudest 10 ms window, body = 60-250 ms, freq by zero crossings) ==" << std::endl;
    {
        const auto kitNames = factoryKitNames();
        for (int k = 0; k < kitNames.size(); ++k)
        {
            proc->loadKit (k);
            setParam (*proc, ids::revReturn, 0.0f);
            setParam (*proc, ids::dlyReturn, 0.0f);
            auto buf = run (*proc, (int) kRate, [&] (juce::MidiBuffer& mb, int pos)
            {
                if (pos == 0) mb.addEvent (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 120), 0);
            });
            const float* d = buf.getReadPointer (0);
            auto rmsDb = [&] (double t0, double t1)
            {
                const int a0 = (int) (t0 * kRate), a1 = (int) (t1 * kRate);
                double e = 0; for (int i = a0; i < a1; ++i) e += (double) d[i] * d[i];
                return juce::Decibels::gainToDecibels ((float) std::sqrt (e / std::max (1, a1 - a0)), -120.0f);
            };
            auto freq = [&] (double t0, double t1)
            {
                const int a0 = (int) (t0 * kRate), a1 = (int) (t1 * kRate);
                int z = 0; for (int i = a0 + 1; i < a1; ++i) if ((d[i - 1] < 0) != (d[i] < 0)) ++z;
                return (int) (z * 0.5 * kRate / std::max (1, a1 - a0));
            };
            float best = -120.0f;
            for (double t = 0; t < 0.1; t += 0.001) best = std::max (best, rmsDb (t, t + 0.01));
            std::cout << "  " << kitNames[k].paddedRight (' ', 14)
                      << " peak10 " << juce::String (best, 1).paddedLeft (' ', 6) << " dB"
                      << "  0-60ms " << juce::String (rmsDb (0, 0.06), 1).paddedLeft (' ', 6)
                      << "  body " << juce::String (rmsDb (0.06, 0.25), 1).paddedLeft (' ', 6)
                      << "  freq 0-5/5-15/15-40/60-200ms: " << freq (0, 0.005) << "/" << freq (0.005, 0.015) << "/"
                      << freq (0.015, 0.04) << "/" << freq (0.06, 0.2) << " Hz" << std::endl;
            writeWav (outDir.getChildFile ("kitkick_" + kitNames[k].replaceCharacter (' ', '_') + ".wav"), buf);
        }
    }

    // ---- 2. kits x patterns with the internal sequencer -------------------------
    std::cout << "== Kits x patterns ==" << std::endl;
    const auto kits = factoryKitNames();
    const auto pats = factoryPatternNames();
    double renderSeconds = 0, audioSeconds = 0;
    for (int k = 0; k < kits.size(); ++k)
    {
        proc->loadKit (k);
        setParam (*proc, ids::tempo, k == 3 ? 145.0f : 132.0f);
        for (int p = 0; p < pats.size(); ++p)
        {
            setParam (*proc, ids::pattern, (float) (p + 1));
            setParam (*proc, ids::fill, p == 7 ? 1.0f : 0.0f);
            proc->internalPlay.store (false);
            run (*proc, kBlock);
            proc->internalPlay.store (true);
            const int len = (int) (kRate * 8.0);
            const auto t0 = juce::Time::getHighResolutionTicks();
            auto buf = run (*proc, len);
            renderSeconds += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
            audioSeconds += len / kRate;
            auto s = analyse (buf);
            check (s.finite, kits[k] + " / " + pats[p] + " produced NaN/Inf");
            check (s.peak > 0.05f, kits[k] + " / " + pats[p] + " is silent");
            check (s.peak <= 1.0001f, kits[k] + " / " + pats[p] + " exceeds 0 dBFS");
            if (p < 5 || k == 0)
                writeWav (outDir.getChildFile ("kit" + juce::String (k) + "_pat" + juce::String (p + 1) + ".wav"), buf);
            std::cout << "  " << kits[k].paddedRight (' ', 14) << " " << pats[p].paddedRight (' ', 13)
                      << " peak " << juce::String (juce::Decibels::gainToDecibels (s.peak), 1).paddedLeft (' ', 6) << " dB"
                      << "  rms " << juce::String (juce::Decibels::gainToDecibels (s.rms), 1).paddedLeft (' ', 6) << " dB" << std::endl;
        }
    }
    proc->internalPlay.store (false);
    setParam (*proc, ids::fill, 0.0f);
    const double cpu = 100.0 * renderSeconds / audioSeconds;
    std::cout << "== CPU: " << juce::String (cpu, 2) << " % of one core in real time ("
              << juce::String (audioSeconds, 0) << " s of audio rendered in " << juce::String (renderSeconds, 2) << " s) ==" << std::endl;
    check (cpu < 25.0, "CPU usage unexpectedly high");

    // ---- 2b. per-track rates ------------------------------------------------------
    {
        std::cout << "== Per-track rates (one 4/4 bar at 120 BPM) ==" << std::endl;
        auto bank = std::make_unique<PatternBank>();
        auto fillTrack = [&] (int v, int len, int rate)
        {
            bank->setLength (0, v, len);
            bank->setRate (0, v, rate);
            for (int i = 0; i < len; ++i) bank->set (0, v, i, step::make (100));
        };
        fillTrack (Kick, 4, 2);      // 1/4
        fillTrack (ClosedHat, 16, 8); // 1/32
        fillTrack (Snare, 16, 0);    // global (1/16)
        fillTrack (OpenHat, 3, 3);   // 1/4 T
        fillTrack (Clap, 4, 1);      // 1/2
        auto engine = std::make_unique<SequencerEngine>();
        SeqSettings ss; ss.stepBeats = 0.25f; ss.swing = 0.5f;
        TransportState ts; ts.playing = true; ts.bpm = 120.0;
        const double fsr = 48000.0; const int blk = 512;
        const int barSamples = (int) (fsr * 2.0);   // 4 beats at 120 BPM
        std::array<int, kNumVoices> count {};
        std::vector<int> kickAt;
        SeqEvent ev[SequencerEngine::kMaxEvents];
        for (int pos = 0; pos < barSamples; pos += blk)
        {
            ts.ppq = pos * ts.bpm / (60.0 * fsr);
            const int nEv = engine->process (ts, ss, *bank, std::min (blk, barSamples - pos), fsr, ev);
            for (int i = 0; i < nEv; ++i)
            {
                ++count[(size_t) ev[i].voice];
                if (ev[i].voice == Kick) kickAt.push_back (pos + ev[i].offset);
            }
        }
        auto expect = [&] (int v, int n, const char* what)
        {
            std::cout << "  " << juce::String (what).paddedRight (' ', 18) << count[(size_t) v] << " hits (expected " << n << ")" << std::endl;
            check (count[(size_t) v] == n, juce::String (what) + " hit count");
        };
        expect (Kick, 4, "Kick 1/4");
        expect (Clap, 2, "Clap 1/2");
        expect (OpenHat, 6, "Open hat 1/4 T");
        expect (Snare, 16, "Snare global 1/16");
        expect (ClosedHat, 32, "Closed hat 1/32");
        bool onBeat = kickAt.size() == 4;
        for (size_t i = 0; i < kickAt.size(); ++i) onBeat = onBeat && std::abs (kickAt[i] - (int) i * 24000) <= 1;
        check (onBeat, "kick 1/4 lands exactly on the beats");

        auto copy = std::make_unique<PatternBank>();
        copy->fromValueTree (bank->toValueTree());
        check (copy->rate (0, ClosedHat) == 8 && copy->rate (0, OpenHat) == 3 && copy->rate (0, Snare) == 0,
               "track rates survive save / load");
    }

    // ---- 3. state round trip ----------------------------------------------------------
    {
        proc->bank.set (5, Perc, 13, step::make (77, 40, 3, step::OneOfFour, -12));
        proc->bank.setLength (5, Perc, 13 + 20);
        setParam (*proc, vpid (Kick, ids::decay), 0.123f);
        juce::MemoryBlock mb;
        proc->getStateInformation (mb);
        auto other = std::make_unique<DrumalogProcessor>();
        other->setStateInformation (mb.getData(), (int) mb.getSize());
        const uint32_t s = other->bank.get (5, Perc, 13);
        check (step::vel (s) == 77 && step::prob (s) == 40 && step::ratchet (s) == 3 && step::cond (s) == step::OneOfFour && step::nudge (s) == -12,
               "step attributes survive state round trip");
        check (other->bank.length (5, Perc) == 33, "track length survives state round trip");
        check (std::abs (other->state.getRawParameterValue (vpid (Kick, ids::decay))->load() - 0.123f) < 0.002f, "parameter survives state round trip");
        std::cout << "== State round trip: " << mb.getSize() << " bytes ==" << std::endl;
    }

    // ---- 4. editor snapshot -------------------------------------------------------------
    {
        proc->loadKit (3);
        setParam (*proc, ids::pattern, 4.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        ed->setSize (DrumalogEditor::baseWidth, DrumalogEditor::baseHeight);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile ("ui.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
        std::cout << "== UI snapshot: " << f.getFullPathName() << " ==" << std::endl;
    }

    std::cout << (failures == 0 ? "ALL CHECKS PASSED" : juce::String (failures) + " CHECK(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
