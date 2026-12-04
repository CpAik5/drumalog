#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace dl;

namespace
{
    inline float dbToGain (float db) noexcept { return db <= -59.9f ? 0.0f : std::pow (10.0f, db * 0.05f); }
}

DrumalogProcessor::BusesProperties DrumalogProcessor::makeBuses()
{
    {
        auto b = BusesProperties()
                     .withOutput ("Main", juce::AudioChannelSet::stereo(), true);
        for (int i = 1; i <= kNumAuxOuts; ++i)
            b = b.withOutput (outputName (i), juce::AudioChannelSet::stereo(), false);
        return b;
    }
}

DrumalogProcessor::DrumalogProcessor()
    : AudioProcessor (makeBuses()),
      state (*this, nullptr, "DRUMALOG", createParameterLayout())
{
    voices[Kick]      = std::make_unique<KickVoice>();
    voices[Snare]     = std::make_unique<SnareVoice>();
    voices[Clap]      = std::make_unique<ClapVoice>();
    voices[Rim]       = std::make_unique<RimVoice>();
    voices[ClosedHat] = std::make_unique<HatVoice> (false);
    voices[OpenHat]   = std::make_unique<HatVoice> (true);
    voices[Shaker]    = std::make_unique<ShakerVoice>();
    voices[TomLo]     = std::make_unique<TomVoice> (82.0f);
    voices[TomMid]    = std::make_unique<TomVoice> (123.0f);
    voices[TomHi]     = std::make_unique<TomVoice> (184.0f);
    voices[Bell]      = std::make_unique<BellVoice>();
    voices[Perc]      = std::make_unique<PercVoice>();

    for (int v = 0; v < kNumVoices; ++v)
    {
        auto get = [&] (const char* id) { return state.getRawParameterValue (vpid (v, id)); };
        vp[(size_t) v] = { get (ids::level), get (ids::pan), get (ids::tune), get (ids::decay), get (ids::tone),
                           get (ids::snap), get (ids::a), get (ids::b), get (ids::drive), get (ids::model),
                           get (ids::sendD), get (ids::sendR), get (ids::choke), get (ids::out), get (ids::mute), get (ids::solo) };
        velGain[(size_t) v] = 1.0f;
        smoothedLevel[(size_t) v] = dbToGain (vp[(size_t) v].level->load());
    }
    auto m = [&] (const char* id) { return state.getRawParameterValue (id); };
    pVolume = m (ids::volume);  pSwing = m (ids::swing);   pDynamics = m (ids::dynamics);
    pAnalog = m (ids::analog);  pHumanize = m (ids::humanize); pDuck = m (ids::duck);
    pDrive = m (ids::mdrive);   pLow = m (ids::low);       pComp = m (ids::comp);
    pFilter = m (ids::filter);  pFilterRes = m (ids::filterRes);
    pDlyTime = m (ids::dlyTime); pDlyFb = m (ids::dlyFb);  pDlyTone = m (ids::dlyTone);
    pDlyRet = m (ids::dlyReturn); pDlyPing = m (ids::dlyPing);
    pRevSize = m (ids::revSize); pRevDamp = m (ids::revDamp); pRevRet = m (ids::revReturn);
    pTempo = m (ids::tempo);    pRate = m (ids::rate);     pPattern = m (ids::pattern);
    pSwitchQ = m (ids::switchQ); pFill = m (ids::fill);

    loadFactoryPatterns (bank);
    startTimerHz (15);
}

DrumalogProcessor::~DrumalogProcessor() { stopTimer(); }

bool DrumalogProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& set = layouts.outputBuses.getReference (i);
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo()) return false;
    }
    return layouts.inputBuses.isEmpty() || layouts.getMainInputChannelSet().isDisabled();
}

void DrumalogProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxChunk = juce::jlimit (32, 2048, samplesPerBlock > 0 ? samplesPerBlock : 512);
    for (auto* v : { &scratch, &mainL, &mainR, &sendDL, &sendDR, &sendRL, &sendRR, &duckBuf })
        v->assign ((size_t) maxChunk, 0.0f);
    for (auto& v : voices) v->prepare ((float) sampleRate);
    master.prepare (sampleRate, maxChunk);
    duckAtt = 1.0f - std::exp (-1.0f / (0.002f * (float) sampleRate));
    duckRel = std::exp (-1.0f / (0.09f * (float) sampleRate));
    levelSmooth = 1.0f - std::exp (-1.0f / (0.01f * (float) sampleRate));
    seq.reset();
}

int DrumalogProcessor::voiceForNote (int note) const noexcept
{
    for (int v = 0; v < kNumVoices; ++v)
        if (voiceInfo (v).midiNote == note) return v;
    switch (note)
    {
        case 35: return Kick;
        case 40: return Snare;
        case 44: return ClosedHat;
        case 43: return TomLo;
        case 47: return TomMid;
        case 50: return TomHi;
        case 54: return Shaker;
        case 76: return Perc;
        default: return -1;
    }
}

void DrumalogProcessor::previewVoice (int voice, float) noexcept
{
    if (voice >= 0 && voice < kNumVoices)
        previewMask.fetch_or (1u << voice);
}

void DrumalogProcessor::triggerVoice (int v, float velocity) noexcept
{
    auto& p = vp[(size_t) v];
    if (p.mute->load() > 0.5f || (anySolo && p.solo->load() < 0.5f)) return;

    const int group = (int) p.choke->load();
    if (group > 0)
        for (int o = 0; o < kNumVoices; ++o)
            if (o != v && (int) vp[(size_t) o].choke->load() == group)
                voices[(size_t) o]->choke();

    VoiceParams params;
    params.tune  = p.tune->load();
    params.decay = p.decay->load();
    params.tone  = p.tone->load();
    params.snap  = p.snap->load();
    params.a     = p.a->load();
    params.b     = p.b->load();
    params.drive = p.drive->load();
    params.model = (int) p.model->load();

    const float dyn = pDynamics->load();
    velGain[(size_t) v] = (1.0f - dyn) + dyn * std::pow (velocity, 1.5f);

    const float analog = pAnalog->load();
    const float tuneOff = (rng.nextFloat() * 2.0f - 1.0f) * analog * 0.2f;   // up to +-20 cents
    const float decScale = 1.0f + (rng.nextFloat() * 2.0f - 1.0f) * analog * 0.08f;
    voices[(size_t) v]->trigger (params, velocity, tuneOff, decScale);
    hitCount[(size_t) v].fetch_add (1, std::memory_order_relaxed);

    if (v == Kick) duckTarget = 1.0f;
}

void DrumalogProcessor::renderSegment (int a, int b, int)
{
    const int m = b - a;
    if (m <= 0) return;

    const float duckAmt = pDuck->load();
    for (int i = a; i < b; ++i)
    {
        duckEnv += (duckTarget - duckEnv) * duckAtt;
        duckTarget *= duckRel;
        duckBuf[(size_t) i] = 1.0f - duckAmt * 0.85f * duckEnv;
    }

    for (int v = 0; v < kNumVoices; ++v)
    {
        auto& voice = *voices[(size_t) v];
        if (! voice.isActive()) continue;
        auto& p = vp[(size_t) v];

        voice.render (scratch.data() + a, m);

        const float target = dbToGain (p.level->load());
        float pl, pr;
        panGains (p.pan->load(), pl, pr);
        const int outIdx = juce::jlimit (0, kNumAuxOuts, (int) p.out->load());
        float* L = mainL.data();
        float* R = mainR.data();
        if (outIdx > 0 && outPtrs[(size_t) (2 * outIdx)] != nullptr)
        {
            L = outPtrs[(size_t) (2 * outIdx)];
            R = outPtrs[(size_t) (2 * outIdx + 1)];
        }
        const float sd = p.sendD->load(), srv = p.sendR->load();
        const bool duckIt = v != Kick && duckAmt > 0.0f;
        const float vg = velGain[(size_t) v];
        float lvl = smoothedLevel[(size_t) v];

        for (int i = a; i < b; ++i)
        {
            lvl += levelSmooth * (target - lvl);
            float s = scratch[(size_t) i] * lvl * vg;
            if (duckIt) s *= duckBuf[(size_t) i];
            const float l = s * pl, r = s * pr;
            L[i] += l; R[i] += r;
            sendDL[(size_t) i] += l * sd; sendDR[(size_t) i] += r * sd;
            sendRL[(size_t) i] += l * srv; sendRR[(size_t) i] += r * srv;
        }
        smoothedLevel[(size_t) v] = lvl;
    }
}

void DrumalogProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int len,
                                      juce::MidiBuffer& midi, const TransportState& ts)
{
    // ---- output pointers --------------------------------------------------
    outPtrs.fill (nullptr);
    for (int bus = 0; bus <= kNumAuxOuts && bus < getBusCount (false); ++bus)
    {
        auto bb = getBusBuffer (buffer, false, bus);
        if (bb.getNumChannels() >= 2)
        {
            outPtrs[(size_t) (2 * bus)]     = bb.getWritePointer (0, start);
            outPtrs[(size_t) (2 * bus + 1)] = bb.getWritePointer (1, start);
        }
    }

    anySolo = false;
    for (auto& p : vp) anySolo = anySolo || p.solo->load() > 0.5f;

    // ---- sequencer -------------------------------------------------------
    SeqSettings ss;
    const int midiReq = midiPatternRequest.load();
    ss.requestedPattern = midiReq >= 0 ? midiReq : juce::jlimit (0, kNumPatterns - 1, (int) pPattern->load() - 1);
    ss.switchMode = (int) pSwitchQ->load();
    ss.stepBeats = rateStepBeats ((int) pRate->load());
    ss.swing = pSwing->load() * 0.01f;
    ss.humanize = pHumanize->load();
    ss.fill = pFill->load() > 0.5f;

    int n = seq.process (ts, ss, bank, len, sr, events);

    // ---- incoming MIDI ---------------------------------------------------
    const double ppqPerSample = ts.bpm / (60.0 * sr);
    const int maxEv = (int) (sizeof (events) / sizeof (events[0]));
    for (const auto meta : midi)
    {
        const int pos = meta.samplePosition;
        if (pos < start || pos >= start + len) continue;
        const auto msg = meta.getMessage();
        if (! msg.isNoteOn()) continue;
        const int note = msg.getNoteNumber();
        if (note < kNumPatterns) { midiPatternRequest.store (note); continue; }
        const int v = voiceForNote (note);
        if (v < 0 || n >= maxEv) continue;
        events[n++] = { pos - start, v, msg.getFloatVelocity() };
        if (recordEnabled.load() && ts.playing)
            seq.recordHit (bank, v, ts.ppq + (pos - start) * ppqPerSample, msg.getVelocity());
    }
    const uint32_t pm = previewMask.exchange (0u);
    for (int v = 0; v < kNumVoices && pm != 0u; ++v)
        if ((pm & (1u << v)) != 0u && n < maxEv)
            events[n++] = { 0, v, 0.85f };

    for (int i = 1; i < n; ++i)
    {
        const SeqEvent e = events[i];
        int j = i - 1;
        while (j >= 0 && events[j].offset > e.offset) { events[j + 1] = events[j]; --j; }
        events[j + 1] = e;
    }

    // ---- render ------------------------------------------------------------
    for (auto* v : { &mainL, &mainR, &sendDL, &sendDR, &sendRL, &sendRR })
        std::fill (v->begin(), v->begin() + len, 0.0f);

    int pos = 0;
    for (int i = 0; i < n; ++i)
    {
        const int off = juce::jlimit (0, len - 1, events[i].offset);
        if (off > pos) { renderSegment (pos, off, start); pos = off; }
        triggerVoice (events[i].voice, events[i].velocity);
    }
    renderSegment (pos, len, start);

    // ---- master bus ------------------------------------------------------
    MasterSettings ms;
    ms.drive = pDrive->load();
    ms.low = pLow->load();
    ms.comp = pComp->load();
    ms.filter = pFilter->load();
    ms.filterRes = pFilterRes->load();
    ms.delaySeconds = (float) (delayTimeBeats ((int) pDlyTime->load()) * 60.0 / juce::jmax (20.0, ts.bpm));
    ms.delayFeedback = pDlyFb->load();
    ms.delayTone = pDlyTone->load();
    ms.delayReturn = pDlyRet->load();
    ms.delayPingPong = pDlyPing->load() > 0.5f;
    ms.reverbSize = pRevSize->load();
    ms.reverbDamp = pRevDamp->load();
    ms.reverbReturn = pRevRet->load();
    ms.volume = dbToGain (pVolume->load());
    master.process (mainL.data(), mainR.data(), sendDL.data(), sendDR.data(), sendRL.data(), sendRR.data(), len, ms);

    float* outL = outPtrs[0];
    float* outR = outPtrs[1];
    if (outL != nullptr && outR != nullptr)
    {
        juce::FloatVectorOperations::copy (outL, mainL.data(), len);
        juce::FloatVectorOperations::copy (outR, mainR.data(), len);
    }
}

void DrumalogProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    bool hostIsPlaying = false;
    double ppq = 0.0, bpm = pTempo->load();
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto p = pos->getPpqPosition()) { ppq = *p; hostIsPlaying = pos->getIsPlaying(); }
        }
    }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    hostPlaying.store (hostIsPlaying);
    currentBpm.store (bpm);

    const bool ip = internalPlay.load() && ! hostIsPlaying;
    if (ip && ! lastInternalPlay) internalPpq = 0.0;
    lastInternalPlay = ip;

    TransportState ts;
    ts.playing = hostIsPlaying || ip;
    ts.ppq = hostIsPlaying ? ppq : internalPpq;
    ts.bpm = bpm;

    const double ppqPerSample = bpm / (60.0 * sr);
    for (int start = 0; start < n; start += maxChunk)
    {
        const int len = std::min (maxChunk, n - start);
        TransportState t2 = ts;
        t2.ppq = ts.ppq + start * ppqPerSample;
        processChunk (buffer, start, len, midi, t2);
    }
    if (ip) internalPpq += n * ppqPerSample;

    // metering (main bus)
    if (buffer.getNumChannels() >= 2)
    {
        const float l = buffer.getMagnitude (0, 0, n), r = buffer.getMagnitude (1, 0, n);
        meterL.store (std::max (l, meterL.load() * 0.92f));
        meterR.store (std::max (r, meterR.load() * 0.92f));
    }
    gainReduction.store (master.getGainReductionDb());
}

// ---------------------------------------------------------------------------
void DrumalogProcessor::timerCallback()
{
    const int req = midiPatternRequest.load();
    if (req >= 0)
    {
        if (auto* p = state.getParameter (ids::pattern))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) (req + 1)));
        int expected = req;
        midiPatternRequest.compare_exchange_strong (expected, -1);
    }
}

void DrumalogProcessor::routeAllOutputs (bool separate)
{
    for (int v = 0; v < kNumVoices; ++v)
        if (auto* p = state.getParameter (vpid (v, ids::out)))
            p->setValueNotifyingHost (p->convertTo0to1 (separate ? (float) (v + 1) : 0.0f));
}

void DrumalogProcessor::loadKit (int index)
{
    applyFactoryKit (index, state);
    kitIndex.store (index);
}

juce::ValueTree DrumalogProcessor::buildPresetTree()
{
    juce::ValueTree root ("DRUMALOG_STATE");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("kit", kitIndex.load(), nullptr);
    root.appendChild (state.copyState(), nullptr);
    root.appendChild (bank.toValueTree(), nullptr);
    return root;
}

void DrumalogProcessor::restoreFromTree (const juce::ValueTree& root)
{
    if (! root.hasType ("DRUMALOG_STATE")) return;
    kitIndex.store ((int) root.getProperty ("kit", 0));
    auto params = root.getChildWithName (state.state.getType());
    if (params.isValid()) state.replaceState (params);
    auto pats = root.getChildWithName ("PATTERNS");
    if (pats.isValid()) bank.fromValueTree (pats);
}

void DrumalogProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = buildPresetTree().createXml())
        copyXmlToBinary (*xml, destData);
}

void DrumalogProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        restoreFromTree (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* DrumalogProcessor::createEditor() { return new DrumalogEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumalogProcessor(); }
