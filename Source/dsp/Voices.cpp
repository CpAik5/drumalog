#include "Voices.h"

namespace dl
{
namespace
{
    // Exponential mapping 0..1 -> lo..hi
    inline float expMap (float x, float lo, float hi) noexcept { return lo * std::pow (hi / lo, clampf (x, 0.0f, 1.0f)); }

    inline float square (float phase) noexcept { return phase < 0.5f ? 1.0f : -1.0f; }

    inline float wrap (float p) noexcept { return p >= 1.0f ? p - 1.0f : p; }

    // Soft "drive" stage with a dry/wet blend so drive = 0 is perfectly clean.
    inline float driveStage (float x, float drive) noexcept
    {
        if (drive <= 0.0005f) return x;
        return lerp (x, warmSat (x, drive), clampf (drive * 4.0f, 0.0f, 1.0f));
    }

    // Smoothstep of an exponential envelope: holds the body longer, then drops.
    inline float punchCurve (float a) noexcept { return a * a * (3.0f - 2.0f * a); }

    inline float polyBlep (float t, float dt) noexcept
    {
        if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
}

// ============================================================================
// KICK  — sine core with exponential pitch sweep (808/909 style), click layer,
// asymmetric saturation and tone low-pass. Models: Analog, Punch, Psy, Dub, Goa, Techno.
// Psy and Goa add a "knock" stage (extra level and drive on the first ~20 ms)
// for a harder transient; Goa also adds a faint descending "laser" sine.
// Techno sits between 808 and 909: round 808-style body and softer sweep, a
// short 909-style hold and knock, warm second harmonic and a tamed top end.
// Hard and Plastic follow modern analog drum machines: the oscillator is
// waveshaped from sine towards a soft square (odd harmonics give the solid
// "thud"), a flat hold precedes the decay, a sharp snap pulse marks the start
// and the amp stage is overdriven.
// ============================================================================
// ----------------------------------------------------------------------------
// Circuit models
//
// 808: the bass drum is a bridged-T resonator held just below oscillation and
// "pinged" by a short trigger pulse (plus a small, delayed retrigger pulse that
// keeps it ringing). Decay = how close the resonator is to self-oscillation.
// The pitch glides down a little at the start because the resonator's tuning
// depends on the signal level. Tone = low-pass after the resonator; a little of
// the excitation pulse bleeds through as the click.
//
// 909: a triangle VCO is swept by an envelope (instant attack, exponential
// decay; TUNE sets its decay), modelled here with a fast and a slow slope from
// ~280 Hz down to the base pitch. A diode/transistor waveshaper rounds the
// triangle towards a sine with some odd harmonics. The VCA decays
// exponentially; ATTACK adds a short pulse plus low-passed noise. Accent
// deepens the pitch chirp and the level.
// ----------------------------------------------------------------------------
namespace
{
    inline float triangle (float ph) noexcept   // starts at 0 rising, like a reset VCO
    {
        return ph < 0.25f ? 4.0f * ph : (ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f);
    }
}

float KickVoice::tick808() noexcept
{
    const float t = (float) n808;
    // pulse shaper: jumps to vTrig, settles towards ~30 % during the 1 ms pulse;
    // when the pulse ends it swings low (about one diode drop, independent of
    // accent) and recovers smoothly to ground. The edges ring the resonator.
    float ex;
    if (n808 < pulseN) ex = vTrig * (0.3f + 0.7f * std::exp (-t / (0.25f * (float) pulseN)));
    else               ex = -vLow * std::exp (-(t - (float) pulseN) / (1.2f * (float) pulseN));
    float drive_in = ex - exPrev;          // band-pass network responds to the edges
    exPrev = ex;

    // retrigger pulse: re-excites the network as its tuning drops back after the attack
    if (n808 >= retrigN && n808 < retrigN + retrigLen)
    {
        const float u = (float) (n808 - retrigN) / (float) retrigLen;
        drive_in += retrigAmp * std::sin (3.14159265f * u) / (float) retrigLen;
    }

    // attack: for ~5 ms the centre frequency is more than an octave higher, with higher Q
    float att = 0.0f;
    if (n808 < pulseN) att = 1.0f;
    else if (n808 < attEndN) { const float u = (t - (float) pulseN) / (float) (attEndN - pulseN); att = 1.0f - u * u * (3.0f - 2.0f * u); }

    // pitch sigh: junction nonlinearity raises the frequency on deep negative swings
    const float y0 = resIm * outScale;
    const float sigh = sighAmt * std::log1p (std::exp (std::min (12.0f * (-y0 - 0.2f), 30.0f))) / 12.0f;

    const float f = fRes * (1.0f + attShift * att) * (1.0f + sigh);
    const float w = 6.28318531f * f / fs;
    const float r = resR + (resRAtt - resR) * att;
    const float c = r * std::cos (w), sn = r * std::sin (w);
    const float re = resRe * c - resIm * sn + drive_in;
    const float im = resRe * sn + resIm * c;
    resRe = re; resIm = im;
    ++n808;
    if (n808 > retrigN + retrigLen) { excLeft = 0; retrigLeft = 0; }

    float y = resIm + bleed * ex;               // a little of the pulse leaks through (the click)
    y = toneLP.lp (y);                          // passive tone low-pass
    y = fastTanh (1.1f * y) * 0.97f;
    y = driveStage (y, drive);
    return y * gain;
}

float KickVoice::tick909() noexcept
{
    const float e = wFast * sweepFast.tick() + (1.0f - wFast) * sweepSlow.tick();
    const float f = std::min (fBase + (fStart - fBase) * e, 0.45f * fs);
    triPhase = wrap (triPhase + f / fs);
    float o = fastTanh (shaperK * triangle (triPhase)) * shaperNorm;   // waveshaper
    if (subAmt > 0.0f) o += subAmt * sinCycle (triPhase * 2.0f);

    float a;
    if (attackLeft > 0)    { a = 1.0f - (float) attackLeft / (float) attackLen; --attackLeft; }
    else if (holdLeft > 0) { a = 1.0f; --holdLeft; }
    else                   { a = amp.tick(); if (punchShape) a = punchCurve (a); }

    // ATTACK: short pulse + low-passed noise burst
    const float ce = clickEnv909.tick();
    const float clk = pulse909 * pulse.tick() + noise909 * ce * noiseLP909.lp (noise.white());

    float x = o * a + clk;
    float drv = drive;
    if (knockAmt > 0.0f)
    {
        const float kn = knock.tick();
        x *= 1.0f + knockAmt * kn;
        drv = clampf (drive + knockAmt * 0.6f * kn, 0.0f, 1.0f);
    }
    if (laserAmt > 0.0f)
    {
        const float lpe = laserPitch.tick();
        laserPhase = wrap (laserPhase + (fBase + (laserTop - fBase) * lpe * lpe) / fs);
        x += laserAmt * laserAmp.tick() * sinCycle (laserPhase);
    }
    x = driveStage (x, drv);
    x = toneLP.lp (x);
    return x * gain;
}

void KickVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    circuit = 0;

    if (model == 0) // ---------------------------------------------------- 808
    {
        circuit = 808;
        fRes = 49.5f * tuneR;                                   // bridged-T centre frequency
        const float t60 = expMap (p.decay, 0.15f, 3.0f) * decayScale;
        resR    = std::exp (-6.9077553f / (t60 * fs));
        resRAtt = std::exp (-6.9077553f / (std::max (t60, 0.3f) * 2.0f * fs));   // higher Q during the attack
        attShift = 0.6f + 1.2f * p.a;                           // PITCH: attack shift (stock ~ +1.1 octave)
        sighAmt  = 0.3f + 1.2f * p.b;                           // SWEEP: amount of pitch sigh
        pulseN   = std::max (4, (int) (0.001f * fs));          // 1 ms trigger pulse
        attEndN  = pulseN + (int) (0.0045f * fs);               // attack shift ends ~5.5 ms in
        retrigN  = (int) (0.0045f * fs);
        retrigLen = std::max (4, (int) (0.002f * fs));
        vTrig = 0.55f + 0.45f * vel;                            // accent raises the rising edge
        vLow  = 0.18f;                                          // falling edge: fixed diode drop
        retrigAmp = 0.0f;
        exPrev = 0.0f; n808 = 0; excLeft = 1; retrigLeft = 1;
        resRe = resIm = 0.0f;
        outScale = 2.4f;                                        // resonator level at the sigh nonlinearity
        bleed = p.snap * 0.35f;
        toneLP.set (expMap (p.tone, 250.0f, 9000.0f), fs);
        drive = p.drive;
        gain = 1.0f;
        return;
    }

    if (model == 1 || model == 2 || model == 4) // ------------- 909 (Psy and Goa use the 909 core)
    {
        circuit = 909;
        fBase = 52.0f * tuneR;
        fStart = expMap (p.a, fBase * 1.5f, 420.0f * tuneR) * (0.85f + 0.15f * vel);   // accent deepens the chirp
        wFast = 0.55f;
        float slowT = expMap (p.b, 0.012f, 0.12f);     // TUNE: decay of the pitch envelope
        float decT  = expMap (p.decay, 0.2f, 1.4f) * decayScale;
        shaperK = 1.7f + p.drive * 1.5f;               // overloading the shaper adds punch
        drive = p.drive * 0.6f;
        knockAmt = 0.0f; laserAmt = 0.0f; subAmt = 0.0f; punchShape = false;
        float holdT = 0.0f;
        if (model == 2) // Psy: short, square-ish, hard knock
        {
            slowT *= 0.6f; decT *= 0.45f; holdT = std::min (decT * 0.25f, 0.05f);
            punchShape = true; knockAmt = 0.6f * (0.7f + 0.3f * vel);
        }
        else if (model == 4) // Goa: classic 909 body, a touch shorter, plus a faint laser zap
        {
            decT *= 0.7f; knockAmt = 0.3f * (0.7f + 0.3f * vel);
            laserAmt = 0.24f * (0.6f + 0.4f * vel);
            laserTop = 2600.0f * tuneR;
        }
        shaperNorm = 1.0f / fastTanh (shaperK);
        sweepFast.setTime (0.004f * 6.9f, fs); sweepFast.trigger();
        sweepSlow.setTime (slowT * 6.9f, fs);  sweepSlow.trigger();
        amp.setTime (decT, fs);                amp.trigger();
        knock.setTime (0.12f, fs);             knock.trigger();
        laserPitch.setTime (0.16f, fs);        laserPitch.trigger();
        laserAmp.setTime (0.16f, fs);          laserAmp.trigger();
        laserPhase = 0.0f;
        pulse.setTime (0.0006f * 6.9f, fs);    pulse.trigger();
        clickEnv909.setTime (0.006f * 6.9f, fs); clickEnv909.trigger();
        noiseLP909.set (5000.0f, fs);
        const float att = p.snap * (0.6f + 0.4f * vel);
        pulse909 = att * 0.9f;
        noise909 = att * 0.5f;
        holdLeft = (int) (holdT * fs);
        attackLen = std::max (1, (int) (0.0003f * fs));
        attackLeft = attackLen;
        toneLP.set (expMap (p.tone, 200.0f, 16000.0f), fs);
        triPhase = 0.0f;
        gain = 0.95f;
        return;
    }

    startGeneric (p, vel, decayScale, tuneR);
}

void KickVoice::startGeneric (const VoiceParams& p, float vel, float decayScale, float tuneR)
{
    f0 = 48.0f * tuneR;

    // Shared engine (KICK 3 style): the body is a sine whose pitch falls audibly
    // from a start frequency to the fundamental (time constant tau, 3-80 ms),
    // a very short pitch "tick" on top gives a tonal transient, plus a little
    // band-passed noise. Amplitude: short hold, then a clean exponential decay.
    float decT    = expMap (p.decay, 0.1f, 2.0f) * decayScale;   // body: seconds to -60 dB
    float depthSt = p.a * 48.0f * (0.85f + 0.15f * vel);          // sweep depth, semitones
    float tau     = expMap (p.b, 0.003f, 0.08f);                  // sweep time constant
    float holdT = 0.0f, attT = 0.0004f, clickT = 0.004f;
    float tickAmt = p.snap, noiseAmt = p.snap * 0.5f;
    float clickHz = 3000.0f, clickQ = 0.8f;
    float toneHz = expMap (p.tone, 120.0f, 18000.0f);
    drive = p.drive;
    subAmt = 0.0f; knockAmt = 0.0f; laserAmt = 0.0f; waveK = 0.0f; pulseAmt = 0.0f;
    squaredSweep = false; punchShape = false;

    switch (model)
    {
        case 0: // Analog (808): gentle drop, long round boom, soft attack
            depthSt *= 0.55f; tau *= 1.6f; decT *= 1.5f;
            tickAmt *= 0.35f; noiseAmt *= 0.3f; attT = 0.0006f;
            break;
        case 1: // Punch (909): short hold, clear sweep, tick and noise click, driven
            holdT = 0.012f; drive += 0.15f; knockAmt = 0.3f; clickHz = 2800.0f;
            break;
        case 2: // Psy: square-ish body that stops hard, fast knock
            holdT = std::min (decT * 0.15f, 0.05f); decT *= 0.6f;
            squaredSweep = true; punchShape = true;
            drive += 0.3f; knockAmt = 0.8f; clickHz = 2200.0f; clickQ = 0.7f;
            break;
        case 3: // Dub: soft attack, slow shallow drop, long warm body
            attT = 0.0025f; depthSt *= 0.5f; tau *= 2.0f; decT *= 1.6f;
            toneHz *= 0.6f; subAmt = 0.12f; tickAmt *= 0.2f; noiseAmt *= 0.3f;
            break;
        case 4: // Goa: psy body plus a faint laser zap
            holdT = std::min (decT * 0.15f, 0.05f); decT *= 0.65f; tau *= 1.2f;
            squaredSweep = true; punchShape = true;
            drive += 0.3f; knockAmt = 0.75f; clickHz = 2400.0f; clickQ = 0.7f;
            laserAmt = 0.26f * (0.6f + 0.4f * vel);
            laserTop = 2600.0f * tuneR;
            break;
        case 5: // Techno: between 808 and 909 - round sweep, short hold, warm and tight
            holdT = 0.01f; depthSt *= 0.9f; tau *= 1.2f; decT *= 0.9f;
            subAmt = 0.06f; tickAmt *= 0.6f; noiseAmt *= 0.5f;
            toneHz = std::min (toneHz, 7000.0f);
            drive += 0.15f; knockAmt = 0.35f; clickHz = 1800.0f; clickQ = 0.6f; clickT = 0.005f;
            break;
        case 6: // Hard: waveshaped body, real hold, snap pulse, overdriven amp
            holdT = std::min (decT * 0.22f, 0.05f); tau *= 0.9f; decT *= 0.8f;
            waveK = 3.2f; drive += 0.25f; knockAmt = 0.3f;
            tickAmt *= 0.8f; noiseAmt *= 0.35f; pulseAmt = 0.55f * p.snap;
            clickHz = 3500.0f;
            punchShape = false;
            break;
        case 7: // Plastic: shorter, brighter and harder, quick sweep
            holdT = 0.015f; depthSt *= 1.1f; tau *= 0.6f; decT *= 0.65f;
            waveK = 4.5f; drive += 0.2f; knockAmt = 0.35f;
            noiseAmt *= 0.6f; pulseAmt = 0.75f * p.snap;
            clickHz = 4000.0f;
            break;
        default: break;
    }

    drive = clampf (drive, 0.0f, 1.0f);
    waveNorm = waveK > 0.0f ? 1.0f / fastTanh (waveK) : 1.0f;
    const float velT = 0.6f + 0.4f * vel;
    knockAmt *= 0.7f + 0.3f * vel;
    clickAmt = noiseAmt * velT;
    pitchK = std::exp2 (depthSt / 12.0f) - 1.0f;
    tickK  = tickAmt * velT * (2200.0f / f0);   // tick starts up to ~2.2 kHz above the body

    amp.setTime (decT, fs);              amp.trigger();
    pitch.setTime (tau * 6.9f, fs);      pitch.trigger();
    tickEnv.setTime (0.0007f * 6.9f, fs); tickEnv.trigger();
    click.setTime (clickT, fs);          click.trigger();
    knock.setTime (0.12f, fs);           knock.trigger();
    laserPitch.setTime (0.16f, fs);      laserPitch.trigger();
    laserAmp.setTime (0.16f, fs);        laserAmp.trigger();
    pulse.setTime (0.0012f * 6.9f, fs);  pulse.trigger();
    laserPhase = 0.0f;
    holdLeft   = (int) (holdT * fs);
    attackLen  = std::max (1, (int) (attT * fs));
    attackLeft = attackLen;
    toneLP.set (toneHz, fs);
    clickBP.set (clickHz * tuneR, clickQ, fs);
    phase = 0.0f;
    gain = 0.95f;
}

float KickVoice::tick() noexcept
{
    if (circuit == 808) return tick808();
    if (circuit == 909) return tick909();
    float pe = pitch.tick();
    if (squaredSweep) pe *= pe;          // faster initial drop for the psy "knock"
    const float f = std::min (f0 * (1.0f + pitchK * pe + tickK * tickEnv.tick()), 0.45f * fs);
    phase = wrap (phase + f / fs);

    float o = sinCycle (phase);
    if (waveK > 0.0f) o = fastTanh (waveK * o) * waveNorm;   // sine -> soft square
    if (subAmt > 0.0f) o += subAmt * sinCycle (phase * 2.0f);

    float a;
    if (attackLeft > 0)      { a = 1.0f - (float) attackLeft / (float) attackLen; --attackLeft; }
    else if (holdLeft > 0)   { a = 1.0f; --holdLeft; }
    else                     { a = amp.tick(); if (punchShape) a = punchCurve (a); }

    const float c = click.tick();
    clickBP.tick (noise.white());
    const float clickSig = c * (clickBP.bp * 1.5f + c * 0.4f);

    float x = o * a + clickAmt * clickSig;
    if (pulseAmt > 0.0f) x += pulseAmt * pulse.tick();          // snap: a short unipolar pulse
    float drv = drive;
    if (knockAmt > 0.0f)
    {
        // knock: push the first ~20 ms louder and harder into the saturator
        const float kn = knock.tick();
        x *= 1.0f + knockAmt * kn;
        drv = clampf (drive + knockAmt * 0.6f * kn, 0.0f, 1.0f);
    }
    if (laserAmt > 0.0f)
    {
        // laser: a quiet sine falling from ~2.6 kHz to the kick pitch
        const float lpe = laserPitch.tick();
        laserPhase = wrap (laserPhase + (f0 + (laserTop - f0) * lpe * lpe) / fs);
        x += laserAmt * laserAmp.tick() * sinCycle (laserPhase);
    }
    x = driveStage (x, drv);
    x = toneLP.lp (x);
    return x * gain;
}

// ============================================================================
// SNARE — two tuned body oscillators with pitch drop + filtered noise ("snappy").
// Models: Analog (808), Punch (909), Tight.
// ============================================================================
void SnareVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    float ratio = 1.78f;
    float bodyT  = expMap (p.decay, 0.04f, 0.45f) * decayScale;
    float noiseT = expMap (p.decay, 0.06f, 0.9f) * decayScale;
    float pitchT = 0.03f;
    f1 = 185.0f * tuneR;

    switch (model)
    {
        case 1: ratio = 1.6f; pitchT = 0.02f; noiseT *= 1.1f; break;            // Punch
        case 2: ratio = 1.5f; f1 *= 1.25f; bodyT *= 0.6f; noiseT *= 0.6f; pitchT = 0.012f; break; // Tight
        case 3: ratio = 1.48f; pitchT = 0.018f; bodyT *= 1.15f; noiseT *= 1.35f; break;         // Fat
        default: break;
    }
    f2 = f1 * ratio;
    bodyAmt  = p.a * 1.1f;
    noiseAmt = p.snap * (0.8f + 0.4f * vel);
    pitchK = std::exp2 ((p.b * (model == 3 ? 16.0f : 12.0f)) / 12.0f) - 1.0f;
    drive = p.drive;

    bodyEnv.setTime (bodyT, fs);   bodyEnv.trigger();
    noiseEnv.setTime (noiseT, fs); noiseEnv.trigger();
    pitchEnv.setTime (pitchT, fs); pitchEnv.trigger();
    snapEnv.setTime (0.008f, fs);  snapEnv.trigger();

    const float nCut = expMap (p.tone, 700.0f, 9000.0f);
    if (model == 3)
    {
        // resonant noise filters: a ringing high-pass plus a peaky band around 4-6 kHz
        noiseHP.set (nCut * 0.8f, 1.6f, fs);
        noiseBP.set (std::min (nCut * 1.9f, 13000.0f), 2.4f, fs);
        noiseLP.set (std::min (nCut * 3.0f, 16000.0f), fs);
    }
    else
    {
        noiseHP.set (nCut, 0.7f, fs);
        noiseBP.set (std::min (nCut * 1.6f, 14000.0f), 0.8f, fs);
    }
    ph1 = 0.0f; ph2 = 0.25f;
    gain = 0.85f;
}

float SnareVoice::tick() noexcept
{
    const float pe = pitchEnv.tick();
    const float pm = 1.0f + pitchK * pe;
    ph1 = wrap (ph1 + f1 * pm / fs);
    ph2 = wrap (ph2 + f2 * pm / fs);

    float body = (sinCycle (ph1) + 0.55f * sinCycle (ph2)) * bodyEnv.tick() * bodyAmt;

    const float n = noise.white();
    noiseHP.tick (n);
    noiseBP.tick (n);
    const float ne = noiseEnv.tick() + snapEnv.tick() * 0.8f;
    float nz;
    if (model == 3)
    {
        // Fat: thick saturated body, ringing noise with its own longer tail
        body = fastTanh (1.8f * body) * 0.85f;
        nz = noiseLP.lp (noiseHP.hp * 0.5f + noiseBP.bp * 0.75f) * ne * noiseAmt * 1.25f;
    }
    else nz = (noiseHP.hp * 0.55f + noiseBP.bp * 0.9f) * ne * noiseAmt;

    float x = body + nz;
    x = driveStage (x, drive);
    return x * gain;
}

// ============================================================================
// CLAP — band-passed noise with a multi-burst envelope (the classic 808/909
// "several hands" trick) followed by a diffuse tail. Models: Analog, Big, Tight.
// ============================================================================
void ClapVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    const float tuneR = semitonesToRatio (p.tune);
    float interval = 0.010f;
    bursts = 4;
    model = p.model;
    switch (p.model)
    {
        case 1: interval = 0.014f; bursts = 5; break;  // Big
        case 2: interval = 0.006f; bursts = 3; break;  // Tight
        case 3: interval = 0.008f; bursts = 4; break;  // Fat: dense, resonant, separate verb tail
        default: break;
    }
    interval *= (0.5f + p.a);           // Spread
    burstLen = std::max (16, (int) (interval * fs));
    burstEnd = burstLen * bursts;
    burstCoef = std::exp (-1.0f / (0.0028f * fs));
    burstE = 0.0f;
    burstAmt = 0.5f + p.snap * 0.9f * (0.7f + 0.3f * vel);
    tailAmt  = 0.2f + p.b * 0.8f;
    tail.setTime (expMap (p.decay, 0.08f, 1.5f) * decayScale, fs);
    tail.v = 0.0f;
    bright = p.tone;
    bp.set ((model == 3 ? 1250.0f : 1100.0f) * tuneR, model == 3 ? 3.0f : 1.4f, fs);
    hp.set (2200.0f * tuneR, 0.7f, fs);
    tailBP.set (950.0f * tuneR, 0.9f, fs);
    tailLP.set (expMap (p.tone, 1800.0f, 9000.0f), fs);
    brightLP.set (expMap (p.tone, 2500.0f, 16000.0f), fs);
    drive = p.drive;
    t = 0;
    gain = 2.3f;
}

float ClapVoice::tick() noexcept
{
    const float n = noise.white();
    bp.tick (n);
    hp.tick (n);
    float src = brightLP.lp (bp.bp * (1.0f - bright * 0.45f) + hp.hp * bright * 0.6f);
    if (model == 3)
    {
        // Fat: bursts through the resonant band-pass, the tail through its own softer filter
        tailBP.tick (n);
        const float te = tail.tick();
        float eb = 0.0f;
        if (t < burstEnd)
        {
            if (t % burstLen == 0)
            {
                burstE = 1.0f;
                if (t == burstEnd - burstLen) tail.trigger (tailAmt);
            }
            else burstE *= burstCoef;
            eb = burstE * burstAmt;
        }
        ++t;
        const float bursty = src * 1.35f * eb;
        const float verb = tailLP.lp (tailBP.bp * 1.6f) * te;
        float x = fastTanh (1.4f * (bursty + verb)) * 0.8f;
        x = driveStage (x, drive);
        return x * gain;
    }

    float e = 0.0f;
    if (t < burstEnd)
    {
        if (t % burstLen == 0)
        {
            burstE = 1.0f;
            if (t == burstEnd - burstLen) tail.trigger (tailAmt);
        }
        else burstE *= burstCoef;
        e = burstE * burstAmt;
    }
    const float te = tail.tick();
    e = std::max (e, te);
    ++t;

    float x = src * e;
    x = driveStage (x, drive);
    return x * gain;
}

// ============================================================================
// RIM — damped resonator pair with hard-ish clipping (808 rimshot), clave/wood
// and metal variants.
// ============================================================================
void RimVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    float d = expMap (p.decay, 0.012f, 0.25f) * decayScale;
    float d2 = d * 0.6f;
    switch (model)
    {
        case 1: f1 = 2450.0f; f2 = 3900.0f; d *= 1.6f; d2 = d * 0.3f; break; // Wood / clave
        case 2: f1 = 830.0f;  f2 = 1220.0f; d *= 2.0f; d2 = d * 0.9f; break; // Metal
        default: f1 = 500.0f; f2 = 1700.0f; break;                            // Analog 808
    }
    f1 *= tuneR; f2 *= tuneR;
    env1.setTime (d, fs);  env1.trigger();
    env2.setTime (d2, fs); env2.trigger();
    click.setTime (0.002f, fs); click.trigger();
    mix2 = p.a;
    clip = p.b;
    clickAmt = p.snap * (0.6f + 0.4f * vel);
    hp.set (expMap (p.tone, 60.0f, 2500.0f), fs);
    drive = p.drive;
    ph1 = ph2 = 0.0f;
    gain = 0.75f;
}

float RimVoice::tick() noexcept
{
    ph1 = wrap (ph1 + f1 / fs);
    ph2 = wrap (ph2 + f2 / fs);
    float s = sinCycle (ph1) * env1.tick() + mix2 * sinCycle (ph2) * env2.tick();
    s += click.tick() * noise.white() * clickAmt;
    s = lerp (s, fastTanh (s * (1.0f + clip * 8.0f)), clip);
    s = hp.hp (s);
    s = driveStage (s, drive);
    return s * gain;
}

// ============================================================================
// HATS — six detuned square oscillators (808 metal bank) + noise through a
// band-pass/high-pass network. Models: Metal (808), Noise (909-ish), Ring.
// ============================================================================
void HatVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    static const float metalHz[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    static const float ringHz[6]  = { 263.0f, 400.0f, 421.0f, 474.0f, 587.0f, 845.0f };
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    const float* hz = model == 2 ? ringHz : metalHz;
    for (int i = 0; i < 6; ++i) inc[i] = hz[i] * tuneR * (model == 2 ? 1.6f : 1.0f) / fs;

    const float decT = (open ? expMap (p.decay, 0.12f, 2.2f) : expMap (p.decay, 0.012f, 0.35f)) * decayScale;
    env.setTime (decT, fs); env.trigger();
    snapEnv.setTime (0.004f, fs); snapEnv.trigger();
    holdLeft = open ? (int) (0.008f * fs) : 0;

    metalAmt = p.a * (model == 1 ? 0.35f : 1.0f);
    snapAmt = p.snap * (0.5f + 0.5f * vel) * 1.5f;
    const float centre = expMap (p.tone, 3500.0f, 13000.0f);
    bp.set (centre, 0.7f + p.b * 4.5f, fs);
    hp.set (std::max (2500.0f, centre * 0.55f), 0.7f, fs);
    hp2.set (9000.0f, 0.7f, fs);
    drive = p.drive;
    gain = 1.6f;
}

float HatVoice::tick() noexcept
{
    float metal;
    if (model == 2)
    {
        for (int i = 0; i < 6; ++i) ph[i] = wrap (ph[i] + inc[i]);
        metal = (square (ph[0]) * square (ph[1]) + square (ph[2]) * square (ph[3]) + square (ph[4]) * square (ph[5])) * (1.0f / 3.0f);
    }
    else
    {
        metal = 0.0f;
        for (int i = 0; i < 6; ++i) { ph[i] = wrap (ph[i] + inc[i]); metal += square (ph[i]); }
        metal *= (1.0f / 6.0f);
    }
    const float n = noise.white();
    const float src = metal * metalAmt + n * (1.0f - metalAmt) * 0.8f;
    bp.tick (src);
    hp.tick (bp.bp);
    hp2.tick (src);

    float e;
    if (holdLeft > 0) { e = 1.0f; --holdLeft; }
    else e = env.tick();
    e += snapEnv.tick() * snapAmt;

    float x = (hp.hp + 0.35f * hp2.hp) * e;
    x = driveStage (x, drive);
    return x * gain;
}

// ============================================================================
// SHAKER — noise with a swelling attack, granular "bead" texture.
// Models: Shaker, Tambourine (adds jingles), Cabasa.
// ============================================================================
void ShakerVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    attackLen = std::max (1, (int) (expMap (1.0f - p.snap, 0.0008f, 0.045f) * fs));
    attackPos = 0;
    env.setTime (expMap (p.decay, 0.03f, 0.7f) * decayScale, fs);
    env.v = 1.0f;
    grain = p.a;
    grainCoef = std::exp (-1.0f / (0.0012f * fs));
    grainEnv = 0.0f;
    float centre = expMap (p.tone, 2500.0f, 12000.0f) * tuneR;
    float q = 0.6f + p.b * 3.5f;
    if (model == 2) { centre *= 1.3f; q += 1.0f; }
    bp.set (centre, q, fs);
    hp.set (2000.0f, 0.7f, fs);
    static const float jingle[3] = { 5400.0f, 7150.0f, 8870.0f };
    for (int i = 0; i < 3; ++i) inc[i] = jingle[i] * tuneR / fs;
    drive = p.drive;
    gain = 1.5f * (0.7f + 0.3f * vel);
}

float ShakerVoice::tick() noexcept
{
    float e;
    if (attackPos < attackLen) { const float r = (float) attackPos / (float) attackLen; e = r * r; ++attackPos; }
    else e = env.tick();

    const float n = noise.white();
    if (noise.uni() < 0.004f) grainEnv = 1.0f;
    grainEnv *= grainCoef;
    float src = lerp (n, n * grainEnv * 3.0f, grain);

    if (model == 1)
    {
        for (int i = 0; i < 3; ++i) ph[i] = wrap (ph[i] + inc[i]);
        src += 0.35f * square (ph[0]) * square (ph[1]) * square (ph[2]);
    }
    bp.tick (src);
    hp.tick (bp.bp);
    float x = hp.hp * e;
    x = driveStage (x, drive);
    return x * gain;
}

// ============================================================================
// TOMS — sine with pitch drop + noise skin. Models: Analog, Punch, Electro.
// ============================================================================
void TomVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    f0 = base * tuneR;
    float decT = expMap (p.decay, 0.08f, 1.6f) * decayScale;
    float drop = p.a * 24.0f;
    float pitchT = 0.12f;
    noiseAmt = p.b * 0.6f;
    switch (model)
    {
        case 1: drop *= 1.2f; pitchT = 0.08f; noiseAmt *= 1.4f; break;     // Punch
        case 2: drop *= 1.6f; pitchT = 0.25f; noiseAmt *= 1.8f; break;     // Electro
        default: break;
    }
    pitchK = std::exp2 (drop * (0.85f + 0.15f * vel) / 12.0f) - 1.0f;
    amp.setTime (decT, fs);           amp.trigger();
    pitch.setTime (pitchT, fs);       pitch.trigger();
    nEnv.setTime (decT * 0.35f, fs);  nEnv.trigger();
    click.setTime (0.003f, fs);       click.trigger();
    clickAmt = p.snap * 0.8f;
    toneLP.set (expMap (p.tone, 300.0f, 16000.0f), fs);
    noiseBP.set (f0 * 5.0f, 0.8f, fs);
    drive = p.drive;
    phase = 0.0f;
    gain = 0.85f;
}

float TomVoice::tick() noexcept
{
    const float pe = pitch.tick();
    phase = wrap (phase + f0 * (1.0f + pitchK * pe) / fs);
    float o = sinCycle (phase);
    if (model == 2) o = lerp (o, 4.0f * std::abs (phase - 0.5f) - 1.0f, 0.3f); // Simmons triangle edge
    noiseBP.tick (noise.white());
    const float c = click.tick();
    float x = o * amp.tick() + noiseBP.bp * nEnv.tick() * noiseAmt * 1.5f + c * c * clickAmt;
    x = toneLP.lp (x);
    x = driveStage (x, drive);
    return x * gain;
}

// ============================================================================
// BELL — 808 cowbell (two squares into a band-pass), agogo, FM metal.
// ============================================================================
void BellVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    const float detune = 1.0f + (p.a - 0.5f) * 0.25f;
    float base1 = 540.0f, base2 = 800.0f;
    if (model == 1) { base1 = 910.0f; base2 = 1365.0f; }
    if (model == 2) { base1 = 620.0f; base2 = 620.0f; }
    inc1 = base1 * tuneR / fs;
    inc2 = base2 * tuneR * detune / fs;
    modInc = inc1 * 1.4142f * detune;
    const float decT = expMap (p.decay, 0.05f, 1.4f) * decayScale;
    env1.setTime (0.035f, fs); env1.trigger();
    env2.setTime (decT, fs);   env2.trigger();
    click.setTime (0.002f, fs); click.trigger();
    ringAmt = 0.15f + p.b * 0.85f;
    clickAmt = p.snap * 0.6f * (0.6f + 0.4f * vel);
    bp.set (expMap (p.tone, 900.0f, 7000.0f) * tuneR, model == 0 ? 2.2f : 1.2f, fs);
    drive = p.drive;
    ph1 = ph2 = modPh = 0.0f;
    gain = model == 0 ? 1.8f : (model == 1 ? 1.5f : 1.1f);
}

float BellVoice::tick() noexcept
{
    ph1 = wrap (ph1 + inc1);
    ph2 = wrap (ph2 + inc2);
    float s;
    if (model == 0)       s = (square (ph1) + square (ph2)) * 0.5f;
    else if (model == 1)  s = (sinCycle (ph1) + 0.7f * sinCycle (ph2)) * 0.6f;
    else
    {
        modPh = wrap (modPh + modInc);
        s = sinCycle (ph1 + 0.45f * env2.v * sinCycle (modPh) + 0.15f * sinCycle (ph2 * 2.76f));
    }
    const float e = env1.tick() * 0.7f + env2.tick() * ringAmt;
    bp.tick (s);
    float x = (model == 0 ? bp.bp : lerp (s, bp.bp, 0.5f)) * e + click.tick() * noise.white() * clickAmt;
    x = driveStage (x, drive);
    return x * gain;
}

// ============================================================================
// PERC — psychedelic / acid percussion: Zap (laser sweep), FM (2-op), Acid
// (saw blip through a resonant envelope filter).
// ============================================================================
void PercVoice::start (const VoiceParams& p, float vel, float decayScale)
{
    static const float ratios[8] = { 0.5f, 1.0f, 1.4142f, 2.0f, 2.76f, 3.5f, 4.2f, 5.4f };
    model = p.model;
    const float tuneR = semitonesToRatio (p.tune);
    f0 = 220.0f * tuneR;
    const float decT = expMap (p.decay, 0.03f, 1.2f) * decayScale;
    float depth = p.a * (model == 0 ? 60.0f : 24.0f);
    pitchK = std::exp2 (depth / 12.0f) - 1.0f;
    amp.setTime (decT, fs);                          amp.trigger();
    pitch.setTime (expMap (p.b, 0.004f, 0.35f), fs); pitch.trigger();
    idx.setTime (decT * 0.5f, fs);                   idx.trigger();
    ratio = ratios[std::min (7, (int) (p.tone * 7.999f))];
    index = p.snap * 6.0f * (0.6f + 0.4f * vel);
    fb = model == 1 ? p.snap * 0.3f : 0.0f;
    cutBase = expMap (p.tone, 120.0f, 2000.0f);
    cutMod  = p.snap * 7000.0f * (0.6f + 0.4f * vel);
    res = 0.7f + p.snap * 6.0f;
    filt.reset();
    filtCounter = 0;
    drive = p.drive;
    pc = pm = last = 0.0f;
    gain = model == 2 ? 0.7f : 0.8f;
}

float PercVoice::tick() noexcept
{
    const float pe = pitch.tick();
    const float f = f0 * (1.0f + pitchK * pe);
    const float dt = f / fs;
    pc = wrap (pc + dt);
    float s;
    if (model == 0)
    {
        s = sinCycle (pc);
    }
    else if (model == 1)
    {
        pm = wrap (pm + dt * ratio);
        s = sinCycle (pc + index * idx.tick() * 0.25f * sinCycle (pm) + fb * last);
        last = s;
    }
    else
    {
        float saw = 2.0f * pc - 1.0f - polyBlep (pc, dt);
        if ((filtCounter++ & 15) == 0)
            filt.set (cutBase + cutMod * idx.v, res, fs);
        idx.tick();
        filt.tick (saw);
        s = fastTanh (filt.lp * 1.5f);
    }
    float x = s * amp.tick();
    x = driveStage (x, drive);
    return x * gain;
}
} // namespace dl
