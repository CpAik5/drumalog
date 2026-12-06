#pragma once
#include "DspUtils.h"
#include <memory>

namespace dl
{
// Parameters a voice reads when it is triggered. Every value is 0..1 except
// tune (semitones) and model (index). Their meaning depends on the voice.
struct VoiceParams
{
    float tune  = 0.0f;
    float decay = 0.5f;
    float tone  = 0.5f;
    float snap  = 0.5f;
    float a     = 0.5f;
    float b     = 0.5f;
    float drive = 0.0f;
    int   model = 0;
};

// Base class: handles declicking on retrigger, choke fades and idle detection.
class DrumVoice
{
public:
    virtual ~DrumVoice() = default;

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        residualCoef = std::exp (-1.0f / (0.004f * fs)); // ~4 ms declick
        chokeCoef    = std::exp (-1.0f / (0.006f * fs)); // ~6 ms choke fade
        dc.setup (fs);
        prepareVoice();
    }

    // velocity 0..1, tuneOffset in semitones (analog drift), decayScale ~1
    void trigger (const VoiceParams& p, float velocity, float tuneOffset, float decayScale)
    {
        residual = lastOut;
        active = true;
        choking = false;
        chokeGain = 1.0f;
        idleCounter = 0;
        VoiceParams q = p;
        q.tune += tuneOffset;
        start (q, clampf (velocity, 0.0f, 1.0f), decayScale);
    }

    void choke() noexcept { if (active) choking = true; }
    bool isActive() const noexcept { return active || std::abs (residual) > 1.0e-5f; }

    // Writes (overwrites) n mono samples into out.
    void render (float* out, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            if (active)
            {
                s = tick();
                if (choking)
                {
                    chokeGain *= chokeCoef;
                    s *= chokeGain;
                    if (chokeGain < 1.0e-4f) active = false;
                }
                if (++idleCounter >= 64)
                {
                    idleCounter = 0;
                    if (finished()) active = false;
                }
            }
            s = dc.tick (s + residual);
            residual = flushDenormal (residual * residualCoef);
            lastOut = s;
            out[i] = s;
        }
    }

protected:
    virtual void prepareVoice() {}
    virtual void start (const VoiceParams& p, float vel, float decayScale) = 0;
    virtual float tick() noexcept = 0;
    virtual bool finished() const noexcept = 0;

    float fs = 44100.0f;
    Noise noise { 0x9e3779b9u };

private:
    bool active = false, choking = false;
    float chokeGain = 1.0f, chokeCoef = 0.99f;
    float residual = 0.0f, residualCoef = 0.99f, lastOut = 0.0f;
    int idleCounter = 0;
    DCBlocker dc;
};

// ---------------------------------------------------------------------------
class KickVoice : public DrumVoice
{
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override
    {
        if (circuit == 808) return excLeft <= 0 && retrigLeft <= 0 && std::abs (resRe) + std::abs (resIm) < 1.0e-5f;
        return holdLeft <= 0 && amp.v < 1.0e-5f;
    }
private:
    // Circuit models: 808 = pulse-excited resonator (bridged-T), 909 = swept
    // triangle VCO + waveshaper + click. 0 = generic synthesized kick engine.
    int circuit = 0;
    float tick808() noexcept;
    void startGeneric (const VoiceParams&, float vel, float decayScale, float tuneR);
    float tick909() noexcept;
    // 808
    float resRe = 0, resIm = 0, resR = 0.999f, resRAtt = 0.999f, fRes = 50, attShift = 1.1f, sighAmt = 0.0f;
    float vTrig = 1, vLow = 0.3f, exPrev = 0, bleed = 0, retrigAmp = 0, outScale = 1;
    int n808 = 0, pulseN = 48, attEndN = 240, retrigN = 260, retrigLen = 96;
    int excLeft = 0, retrigLeft = 0;
    // 909
    float fBase = 50, fStart = 200, wFast = 0.55f, shaperK = 1.7f, shaperNorm = 1, triPhase = 0, pulse909 = 0, noise909 = 0;
    ExpEnv sweepFast, sweepSlow, clickEnv909;
    OnePole noiseLP909;
    int model = 0, holdLeft = 0, attackLeft = 0, attackLen = 1;
    float f0 = 50, pitchK = 0, tickK = 0, phase = 0, drive = 0, clickAmt = 0, gain = 1, subAmt = 0;
    float knockAmt = 0, laserAmt = 0, laserTop = 0, laserPhase = 0;
    float waveK = 0, waveNorm = 1, pulseAmt = 0;   // waveshaped body + snap pulse (Hard / Plastic)
    bool squaredSweep = false, punchShape = false;
    ExpEnv amp, pitch, tickEnv, click, knock, laserPitch, laserAmp, pulse;
    OnePole toneLP, clickHP;
    SVF clickBP;
};

class SnareVoice : public DrumVoice
{
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return bodyEnv.v < 1.0e-5f && noiseEnv.v < 1.0e-5f; }
private:
    int model = 0;
    float f1 = 180, f2 = 330, ph1 = 0, ph2 = 0, pitchK = 0, bodyAmt = 0.5f, noiseAmt = 0.5f, drive = 0, gain = 1;
    ExpEnv bodyEnv, noiseEnv, pitchEnv, snapEnv;
    SVF noiseHP, noiseBP;
    OnePole noiseLP;
};

class ClapVoice : public DrumVoice
{
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return t > burstEnd && tail.v < 1.0e-5f; }
private:
    int model = 0, t = 0, burstLen = 400, burstEnd = 1600, bursts = 4;
    float burstCoef = 0.99f, burstE = 0.0f, bright = 0.5f, tailAmt = 0.6f, drive = 0, gain = 1, burstAmt = 1;
    ExpEnv tail;
    SVF bp, hp, tailBP;
    OnePole brightLP, tailLP;
};

class RimVoice : public DrumVoice
{
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return env1.v < 1.0e-5f && env2.v < 1.0e-5f; }
private:
    int model = 0;
    float f1 = 500, f2 = 1700, ph1 = 0, ph2 = 0, mix2 = 0.5f, clip = 0.5f, drive = 0, gain = 1, clickAmt = 0.5f;
    ExpEnv env1, env2, click;
    OnePole hp;
};

class HatVoice : public DrumVoice
{
public:
    explicit HatVoice (bool openHat) : open (openHat) {}
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return holdLeft <= 0 && env.v < 1.0e-5f; }
private:
    bool open;
    int model = 0, holdLeft = 0;
    float ph[6] {}, inc[6] {}, metalAmt = 0.6f, snapAmt = 0.3f, drive = 0, gain = 1;
    ExpEnv env, snapEnv;
    SVF bp, hp, hp2;
};

class ShakerVoice : public DrumVoice
{
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return attackPos >= attackLen && env.v < 1.0e-5f; }
private:
    int model = 0, attackLen = 100, attackPos = 0;
    float grain = 0.3f, grainEnv = 0, grainCoef = 0.99f, drive = 0, gain = 1;
    float ph[3] {}, inc[3] {};
    ExpEnv env;
    SVF bp, hp;
};

class TomVoice : public DrumVoice
{
public:
    explicit TomVoice (float baseHz) : base (baseHz) {}
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return amp.v < 1.0e-5f && nEnv.v < 1.0e-5f; }
private:
    float base;
    int model = 0;
    float f0 = 100, pitchK = 0, phase = 0, noiseAmt = 0.2f, clickAmt = 0.3f, drive = 0, gain = 1;
    ExpEnv amp, pitch, nEnv, click;
    OnePole toneLP;
    SVF noiseBP;
};

class BellVoice : public DrumVoice
{
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return env1.v < 1.0e-5f && env2.v < 1.0e-5f; }
private:
    int model = 0;
    float ph1 = 0, ph2 = 0, inc1 = 0, inc2 = 0, modPh = 0, modInc = 0, drive = 0, gain = 1, ringAmt = 0.5f, clickAmt = 0.3f;
    ExpEnv env1, env2, click;
    SVF bp;
};

class PercVoice : public DrumVoice
{
protected:
    void start (const VoiceParams&, float, float) override;
    float tick() noexcept override;
    bool finished() const noexcept override { return amp.v < 1.0e-5f; }
private:
    int model = 0;
    float f0 = 220, pitchK = 0, pc = 0, pm = 0, ratio = 2, index = 2, fb = 0, last = 0, drive = 0, gain = 1;
    float cutBase = 500, cutMod = 4000, res = 0.6f;
    int filtCounter = 0;
    ExpEnv amp, pitch, idx;
    SVF filt;
};

} // namespace dl
