#include "MasterBus.h"

namespace dl
{
void Biquad::lowShelf (float fc, float gainDb, float sr) noexcept
{
    // RBJ cookbook low shelf, S = 1
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w0 = kTwoPi * fc / sr;
    const float cw = std::cos (w0), sw = std::sin (w0);
    const float alpha = sw * 0.5f * std::sqrt (2.0f);
    const float sA = 2.0f * std::sqrt (A) * alpha;
    const float a0 = (A + 1) + (A - 1) * cw + sA;
    b0 = (A * ((A + 1) - (A - 1) * cw + sA)) / a0;
    b1 = (2 * A * ((A - 1) - (A + 1) * cw)) / a0;
    b2 = (A * ((A + 1) - (A - 1) * cw - sA)) / a0;
    a1 = (-2 * ((A - 1) + (A + 1) * cw)) / a0;
    a2 = ((A + 1) + (A - 1) * cw - sA) / a0;
}

void Biquad::highPass (float fc, float q, float sr) noexcept
{
    const float w0 = kTwoPi * fc / sr;
    const float cw = std::cos (w0), sw = std::sin (w0);
    const float alpha = sw / (2.0f * q);
    const float a0 = 1 + alpha;
    b0 = ((1 + cw) * 0.5f) / a0;
    b1 = (-(1 + cw)) / a0;
    b2 = ((1 + cw) * 0.5f) / a0;
    a1 = (-2 * cw) / a0;
    a2 = (1 - alpha) / a0;
}

void MasterBus::prepare (double sampleRate, int)
{
    fs = (float) sampleRate;
    bufSize = (int) (fs * 4.0f) + 4;
    bufL.assign ((size_t) bufSize, 0.0f);
    bufR.assign ((size_t) bufSize, 0.0f);
    fbHPL.set (140.0f, fs); fbHPR.set (140.0f, fs);
    reverb.setSampleRate (sampleRate);
    subL.highPass (22.0f, 0.707f, fs); subR = subL;
    attCoef = std::exp (-1.0f / (0.015f * fs));   // lets the kick transient through
    relCoef = std::exp (-1.0f / (0.300f * fs));   // holds the tail down: punch, not pump
    warmLPL.set (14000.0f, fs); warmLPR.set (14000.0f, fs);
    lastTone = lastSize = lastDamp = lastLow = -1.0f;
    reset();
}

void MasterBus::reset()
{
    std::fill (bufL.begin(), bufL.end(), 0.0f);
    std::fill (bufR.begin(), bufR.end(), 0.0f);
    writePos = 0;
    fbLPL.reset(); fbLPR.reset(); fbHPL.reset(); fbHPR.reset();
    reverb.reset();
    shelfL.reset(); shelfR.reset(); subL.reset(); subR.reset();
    filtL.reset(); filtR.reset();
    compEnv = 0.0f; grDb = 0.0f;
}

void MasterBus::process (float* L, float* R, float* dl, float* dr, float* rl, float* rr,
                         int n, const MasterSettings& s) noexcept
{
    // ---- parameter updates (per block) ------------------------------------
    if (! juce::exactlyEqual (s.delayTone, lastTone))
    {
        lastTone = s.delayTone;
        const float hz = 700.0f * std::pow (16.0f, s.delayTone);
        fbLPL.set (hz, fs); fbLPR.set (hz, fs);
    }
    if (! juce::exactlyEqual (s.reverbSize, lastSize) || ! juce::exactlyEqual (s.reverbDamp, lastDamp))
    {
        lastSize = s.reverbSize; lastDamp = s.reverbDamp;
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.3f + 0.69f * s.reverbSize;
        rp.damping = s.reverbDamp;
        rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f; rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
    }
    if (! juce::exactlyEqual (s.low, lastLow))
    {
        lastLow = s.low;
        shelfL.lowShelf (65.0f, s.low * 9.0f, fs);
        shelfR.b0 = shelfL.b0; shelfR.b1 = shelfL.b1; shelfR.b2 = shelfL.b2; shelfR.a1 = shelfL.a1; shelfR.a2 = shelfL.a2;
    }

    // ---- reverb (sends processed in place, wet only) -----------------------
    if (s.reverbReturn > 0.0001f)
        reverb.processStereo (rl, rr, n);

    const float targetDelay = clampf (s.delaySeconds, 0.005f, 3.9f) * fs;
    const float delaySmooth = 1.0f - std::exp (-1.0f / (0.08f * fs));
    const float wowInc = 0.4f / fs;
    const float fb = clampf (s.delayFeedback, 0.0f, 0.97f);

    // compressor settings
    const bool compOn = s.comp > 0.001f;
    const float thresh = -4.0f - 16.0f * s.comp;
    const float ratio = 1.5f + 4.5f * s.comp;
    const float slope = 1.0f - 1.0f / ratio;
    const float makeup = -thresh * slope * 0.35f;

    const float filterTarget = s.filter;
    const float fSmooth = 1.0f - std::exp (-1.0f / (0.02f * fs));
    const float volSmooth = fSmooth;

    float maxGr = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        // ---- tape-style dub delay -----------------------------------------
        float wetDL = 0.0f, wetDR = 0.0f;
        {
            smoothedDelay += delaySmooth * (targetDelay - smoothedDelay);
            wowPhase += wowInc; if (wowPhase >= 1.0f) wowPhase -= 1.0f;
            const float d = smoothedDelay + sinCycle (wowPhase) * 0.0006f * fs;

            float rp = (float) writePos - d;
            while (rp < 0.0f) rp += (float) bufSize;
            const int i0 = (int) rp;
            const int i1 = (i0 + 1) % bufSize;
            const float fr = rp - (float) i0;
            const float yl = bufL[(size_t) i0] + fr * (bufL[(size_t) i1] - bufL[(size_t) i0]);
            const float yr = bufR[(size_t) i0] + fr * (bufR[(size_t) i1] - bufR[(size_t) i0]);

            const float fl = fastTanh (fbHPL.hp (fbLPL.lp (yl)) * 1.1f);
            const float fr2 = fastTanh (fbHPR.hp (fbLPR.lp (yr)) * 1.1f);

            float inL = dl[i], inR = dr[i];
            if (s.delayPingPong)
            {
                const float mono = 0.5f * (inL + inR);
                bufL[(size_t) writePos] = flushDenormal (mono + fb * fr2);
                bufR[(size_t) writePos] = flushDenormal (fb * fl);
            }
            else
            {
                bufL[(size_t) writePos] = flushDenormal (inL + fb * fl);
                bufR[(size_t) writePos] = flushDenormal (inR + fb * fr2);
            }
            if (++writePos >= bufSize) writePos = 0;
            wetDL = yl; wetDR = yr;
        }

        float l = L[i] + wetDL * s.delayReturn + rl[i] * s.reverbReturn * 0.5f;
        float r = R[i] + wetDR * s.delayReturn + rr[i] * s.reverbReturn * 0.5f;

        // ---- low end: sub-sonic clean-up + low shelf ------------------------
        l = shelfL.tick (subL.tick (l));
        r = shelfR.tick (subR.tick (r));

        // ---- glue compressor ---------------------------------------------
        if (compOn)
        {
            const float peak = std::max (std::abs (l), std::abs (r));
            const float c = peak > compEnv ? attCoef : relCoef;
            compEnv = peak + c * (compEnv - peak);
            const float envDb = 20.0f * std::log10 (compEnv + 1.0e-9f);
            const float over = envDb - thresh;
            const float gr = over > 0.0f ? over * slope : 0.0f;
            maxGr = std::max (maxGr, gr);
            const float g = std::pow (10.0f, (makeup - gr) * 0.05f);
            l *= g; r *= g;
        }

        // ---- tape warmth -----------------------------------------------------
        if (s.drive > 0.001f)
        {
            l = warmLPL.lp (lerp (l, warmSat (l * (1.0f + s.drive), s.drive * 0.8f), s.drive));
            r = warmLPR.lp (lerp (r, warmSat (r * (1.0f + s.drive), s.drive * 0.8f), s.drive));
        }

        // ---- DJ filter -------------------------------------------------------
        smoothedFilter += fSmooth * (filterTarget - smoothedFilter);
        if (std::abs (smoothedFilter) > 0.01f)
        {
            if ((filterCounter++ & 7) == 0)
            {
                const float q = 0.6f + s.filterRes * 5.0f;
                const float hz = smoothedFilter < 0.0f
                                     ? 20000.0f * std::pow (0.004f, -smoothedFilter)   // LP sweeps down to ~80 Hz
                                     : 20.0f * std::pow (400.0f, smoothedFilter);      // HP sweeps up to ~8 kHz
                filtL.set (hz, q, fs);
                filtR.set (hz, q, fs);
            }
            filtL.tick (l); filtR.tick (r);
            l = smoothedFilter < 0.0f ? filtL.lp : filtL.hp;
            r = smoothedFilter < 0.0f ? filtR.lp : filtR.hp;
        }

        // ---- volume & soft clip -------------------------------------------------
        smoothedVol += volSmooth * (s.volume - smoothedVol);
        l *= smoothedVol; r *= smoothedVol;
        auto clip = [] (float x) noexcept
        {
            const float a = std::abs (x);
            if (a <= 0.85f) return x;
            const float y = 0.85f + 0.15f * fastTanh ((a - 0.85f) / 0.15f);
            return x < 0.0f ? -y : y;
        };
        L[i] = clip (l);
        R[i] = clip (r);
    }
    grDb = maxGr;
}
} // namespace dl
