// Loads the built Drumalog.vst3 through JUCE's VST3 hosting layer (as a DAW
// would) and stress-tests it: odd block sizes, several sample rates, aux bus
// layouts, transport jumps, state save/restore, parameter sweeps and editor
// open/close.
//   DrumalogHostTest path/to/Drumalog.vst3
#include <juce_audio_utils/juce_audio_utils.h>

namespace
{
int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

struct FakePlayHead : juce::AudioPlayHead
{
    double ppq = 0, bpm = 128; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

bool renderFinite (juce::AudioPluginInstance& p, FakePlayHead& ph, double sr, int block, int totalSamples, float& peak)
{
    juce::AudioBuffer<float> buf (std::max (2, p.getTotalNumOutputChannels()), block);
    juce::MidiBuffer midi;
    bool finite = true;
    int note = 36;
    for (int pos = 0; pos < totalSamples; pos += block)
    {
        midi.clear();
        if ((pos / block) % 37 == 0) midi.addEvent (juce::MidiMessage::noteOn (10, note, (juce::uint8) 110), 0);
        note = note == 56 ? 36 : note + 1;
        buf.clear();
        p.processBlock (buf, midi);
        for (int c = 0; c < buf.getNumChannels(); ++c)
        {
            const float* d = buf.getReadPointer (c);
            for (int i = 0; i < block; ++i)
            {
                if (! std::isfinite (d[i])) finite = false;
                peak = std::max (peak, std::abs (d[i]));
            }
        }
        ph.ppq += block * ph.bpm / (60.0 * sr);
    }
    return finite;
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::cout << "usage: DrumalogHostTest Drumalog.vst3" << std::endl; return 2; }
    const juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);

    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());
    juce::OwnedArray<juce::PluginDescription> types;
    fm.getFormat (0)->findAllTypesForFile (types, file.getFullPathName());
    check (types.size() == 1, "VST3 bundle scanned: " + juce::String (types.size()) + " plugin(s)");
    if (types.isEmpty()) return 1;
    const auto& desc = *types[0];
    std::cout << "  " << desc.name << " by " << desc.manufacturerName << ", category: " << desc.category
              << ", instrument: " << (desc.isInstrument ? "yes" : "no") << std::endl;
    check (desc.isInstrument, "registered as instrument");

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        juce::String err;
        auto inst = fm.createPluginInstance (desc, sr, 512, err);
        check (inst != nullptr, "instantiate @ " + juce::String (sr) + " Hz " + err);
        if (inst == nullptr) continue;
        check (inst->acceptsMidi(), "accepts MIDI");
        check (inst->getParameters().size() > 200, "exposes " + juce::String (inst->getParameters().size()) + " parameters");

        // enable all aux buses
        auto layout = inst->getBusesLayout();
        for (int i = 1; i < layout.outputBuses.size(); ++i) layout.outputBuses.getReference (i) = juce::AudioChannelSet::stereo();
        check (inst->setBusesLayout (layout), "multi-out layout (" + juce::String (layout.outputBuses.size()) + " stereo outs) accepted");

        FakePlayHead ph;
        inst->setPlayHead (&ph);
        for (int block : { 1, 17, 64, 256, 1000, 4096 })
        {
            inst->releaseResources();
            inst->setRateAndBufferSizeDetails (sr, block);
            inst->prepareToPlay (sr, block);
            float peak = 0;
            ph.ppq = 0; ph.playing = true;
            const bool ok = renderFinite (*inst, ph, sr, block, (int) sr * 3, peak);
            check (ok && peak > 0.01f && peak <= 1.0001f,
                   "block " + juce::String (block).paddedLeft (' ', 4) + ": finite, peak " + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dB");
        }

        // transport jumps / loops / stop
        {
            float peak = 0; bool ok = true;
            for (int i = 0; i < 20; ++i)
            {
                ph.ppq = (i * 7) % 13 * 1.37; ph.playing = (i % 5) != 4;
                ok &= renderFinite (*inst, ph, sr, 512, 512 * 20, peak);
            }
            check (ok, "transport jumps & stop/start");
        }

        // multi-out routing: send every voice to its own output and check each output carries audio
        if (sr == 48000.0)
        {
            int routed = 0;
            for (auto* prm : inst->getParameters())
                if (prm->getName (64).endsWith ("Output"))
                {
                    prm->setValue ((float) (++routed) / (float) (prm->getNumSteps() - 1));
                    prm->setValue (prm->getValue());
                }
            inst->releaseResources();
            inst->setRateAndBufferSizeDetails (sr, 512);
            inst->prepareToPlay (sr, 512);
            ph.playing = false;
            juce::AudioBuffer<float> buf (inst->getTotalNumOutputChannels(), 512);
            std::vector<float> busPeak ((size_t) inst->getBusCount (false), 0.0f);
            const int notes[] = { 36, 38, 39, 37, 42, 46, 70, 41, 45, 48, 56, 75 };
            for (int blk = 0; blk < 200; ++blk)
            {
                juce::MidiBuffer midi;
                if (blk % 16 == 0) midi.addEvent (juce::MidiMessage::noteOn (10, notes[(blk / 16) % 12], (juce::uint8) 120), 0);
                buf.clear();
                inst->processBlock (buf, midi);
                for (int bus = 0; bus < inst->getBusCount (false); ++bus)
                {
                    const int ch0 = inst->getChannelIndexInProcessBlockBuffer (false, bus, 0);
                    busPeak[(size_t) bus] = std::max (busPeak[(size_t) bus], buf.getMagnitude (ch0, 0, 512));
                }
            }
            int live = 0;
            for (size_t bus = 1; bus < busPeak.size(); ++bus) live += busPeak[bus] > 0.001f ? 1 : 0;
            check (routed == 12 && live == 12, "routed " + juce::String (routed) + ", main peak " + juce::String (busPeak[0]) + "; per-voice outputs: " + juce::String (live) + " of " + juce::String ((int) busPeak.size() - 1) + " voice outputs carry audio");
            for (auto* prm : inst->getParameters())
                if (prm->getName (64).endsWith ("Output")) prm->setValue (0.0f);
            ph.playing = true;
        }

        // parameter sweep: random values for every parameter while playing
        {
            juce::Random rng (42);
            float peak = 0; bool ok = true;
            for (int round = 0; round < 6; ++round)
            {
                for (auto* prm : inst->getParameters())
                    if (! prm->getName (64).contains ("Mute") && ! prm->getName (64).contains ("Solo") && ! prm->getName (64).endsWith ("Output"))
                        prm->setValue (rng.nextFloat());
                ok &= renderFinite (*inst, ph, sr, 512, (int) sr, peak);
            }
            check (ok && peak <= 1.0001f, "random parameter sweep stays finite, peak " + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dB");
        }

        // state
        {
            juce::MemoryBlock mb;
            inst->getStateInformation (mb);
            auto* p0 = inst->getParameters()[3];
            const float before = p0->getValue();
            p0->setValue (before > 0.5f ? 0.1f : 0.9f);
            inst->setStateInformation (mb.getData(), (int) mb.getSize());
            check (std::abs (p0->getValue() - before) < 0.01f, "state restore (" + juce::String ((int) mb.getSize()) + " bytes)");
        }

        // editor
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            check (ed != nullptr && ed->getWidth() > 600, "editor opens (" + (ed ? juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight()) : juce::String()) + ")");
            if (ed) { ed->setSize (ed->getWidth() * 3 / 2, ed->getHeight() * 3 / 2); juce::Image img = ed->createComponentSnapshot (ed->getLocalBounds()); }
            ed.reset();
            check (true, "editor closes");
        }
        inst->releaseResources();
    }

    std::cout << (failures == 0 ? "HOST TEST PASSED" : juce::String (failures) + " HOST CHECK(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
