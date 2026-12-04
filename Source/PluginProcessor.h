#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Sequencer.h"
#include "dsp/Voices.h"
#include "dsp/MasterBus.h"

class DrumalogProcessor : public juce::AudioProcessor,
                          private juce::Timer
{
public:
    DrumalogProcessor();
    ~DrumalogProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Drumalog"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- shared with the editor ------------------------------------------
    juce::AudioProcessorValueTreeState state;
    dl::PatternBank bank;
    dl::SequencerEngine seq;

    std::atomic<bool> internalPlay { false };
    std::atomic<bool> recordEnabled { false };
    std::atomic<bool> hostPlaying { false };
    std::atomic<double> currentBpm { 120.0 };
    std::atomic<int> hitCount[dl::kNumVoices] {};
    std::atomic<float> meterL { 0.0f }, meterR { 0.0f }, gainReduction { 0.0f };
    std::atomic<int> kitIndex { 0 };

    void previewVoice (int voice, float velocity = 0.85f) noexcept;
    void loadKit (int index);
    void routeAllOutputs (bool separate);   // true: each voice to its own output
    juce::ValueTree buildPresetTree();
    void restoreFromTree (const juce::ValueTree&);

private:
    static BusesProperties makeBuses();
    void timerCallback() override;
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int len,
                       juce::MidiBuffer& midi, const dl::TransportState& ts);
    void renderSegment (int start, int end, int chunkStart);
    void triggerVoice (int voice, float velocity) noexcept;
    int voiceForNote (int note) const noexcept;

    std::array<std::unique_ptr<dl::DrumVoice>, dl::kNumVoices> voices;

    // cached parameter pointers
    struct VoiceParamPtrs
    {
        std::atomic<float>* level; std::atomic<float>* pan; std::atomic<float>* tune; std::atomic<float>* decay;
        std::atomic<float>* tone; std::atomic<float>* snap; std::atomic<float>* a; std::atomic<float>* b;
        std::atomic<float>* drive; std::atomic<float>* model; std::atomic<float>* sendD; std::atomic<float>* sendR;
        std::atomic<float>* choke; std::atomic<float>* out; std::atomic<float>* mute; std::atomic<float>* solo;
    };
    std::array<VoiceParamPtrs, dl::kNumVoices> vp {};
    std::atomic<float>* pVolume = nullptr; std::atomic<float>* pSwing = nullptr; std::atomic<float>* pDynamics = nullptr;
    std::atomic<float>* pAnalog = nullptr; std::atomic<float>* pHumanize = nullptr; std::atomic<float>* pDuck = nullptr;
    std::atomic<float>* pDrive = nullptr; std::atomic<float>* pLow = nullptr; std::atomic<float>* pComp = nullptr;
    std::atomic<float>* pFilter = nullptr; std::atomic<float>* pFilterRes = nullptr; std::atomic<float>* pDlyTime = nullptr;
    std::atomic<float>* pDlyFb = nullptr; std::atomic<float>* pDlyTone = nullptr; std::atomic<float>* pDlyRet = nullptr;
    std::atomic<float>* pDlyPing = nullptr; std::atomic<float>* pRevSize = nullptr; std::atomic<float>* pRevDamp = nullptr;
    std::atomic<float>* pRevRet = nullptr; std::atomic<float>* pTempo = nullptr; std::atomic<float>* pRate = nullptr;
    std::atomic<float>* pPattern = nullptr; std::atomic<float>* pSwitchQ = nullptr; std::atomic<float>* pFill = nullptr;

    // audio state
    double sr = 44100.0;
    int maxChunk = 512;
    std::vector<float> scratch, mainL, mainR, sendDL, sendDR, sendRL, sendRR, duckBuf;
    std::array<float, dl::kNumVoices> velGain {}, smoothedLevel {};
    float duckEnv = 0.0f, duckTarget = 0.0f, duckAtt = 0.0f, duckRel = 0.0f;
    float levelSmooth = 0.001f;
    bool anySolo = false;
    double internalPpq = 0.0;
    bool lastInternalPlay = false;
    std::atomic<uint32_t> previewMask { 0 };
    std::atomic<int> midiPatternRequest { -1 };
    juce::Random rng;
    dl::MasterBus master;
    dl::SeqEvent events[dl::SequencerEngine::kMaxEvents + 256];

    // per-chunk output pointers
    std::array<float*, 2 * (1 + dl::kNumAuxOuts)> outPtrs {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumalogProcessor)
};
