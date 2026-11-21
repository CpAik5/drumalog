#pragma once
#include "DspUtils.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace dl
{
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;
    inline float tick (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }
    void lowShelf (float fc, float gainDb, float sr) noexcept;
    void highPass (float fc, float q, float sr) noexcept;
};

struct MasterSettings
{
    float drive = 0.2f;      // 0..1 tape warmth
    float low = 0.3f;        // 0..1 low shelf boost
    float comp = 0.3f;       // 0..1 glue compression
    float filter = 0.0f;     // -1 (LP) .. 0 (off) .. +1 (HP)
    float filterRes = 0.3f;  // 0..1
    float delaySeconds = 0.375f;
    float delayFeedback = 0.45f;
    float delayTone = 0.5f;
    float delayReturn = 0.5f;
    bool  delayPingPong = true;
    float reverbSize = 0.5f;
    float reverbDamp = 0.5f;
    float reverbReturn = 0.3f;
    float volume = 1.0f;     // linear
};

class MasterBus
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();

    // L/R: dry mix in, master out. dl/dr, rl/rr: send buses (modified in place).
    void process (float* L, float* R, float* dl, float* dr, float* rl, float* rr,
                  int n, const MasterSettings& s) noexcept;

    float getGainReductionDb() const noexcept { return grDb; }

private:
    float fs = 44100.0f;

    // Delay
    std::vector<float> bufL, bufR;
    int writePos = 0, bufSize = 1;
    float smoothedDelay = 0.3f, wowPhase = 0.0f;
    OnePole fbLPL, fbLPR, fbHPL, fbHPR;
    float lastTone = -1.0f;

    // Reverb
    juce::Reverb reverb;
    float lastSize = -1, lastDamp = -1;

    // Low end
    Biquad shelfL, shelfR, subL, subR;
    float lastLow = -1.0f;

    // Compressor
    float compEnv = 0.0f, attCoef = 0.0f, relCoef = 0.0f, grDb = 0.0f;

    // Warmth
    OnePole warmLPL, warmLPR;

    // DJ filter
    SVF filtL, filtR;
    float smoothedFilter = 0.0f;
    int filterCounter = 0;

    float smoothedVol = 1.0f;
};
} // namespace dl
