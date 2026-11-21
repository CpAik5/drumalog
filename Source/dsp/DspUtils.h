#pragma once
// Lightweight, allocation-free DSP building blocks used by every voice.
// Everything here is header-only and branch-light so the compiler can inline it.

#include <cmath>
#include <cstdint>
#include <algorithm>

namespace dl
{
constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float lo, float hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerp (float a, float b, float t) noexcept     { return a + (b - a) * t; }

// Sine of a normalised phase (0..1). 5th-order odd polynomial, max error ~0.0001.
inline float sinCycle (float phase) noexcept
{
    phase -= std::floor (phase);
    float x = phase < 0.5f ? phase : phase - 1.0f; // -0.5 .. 0.5
    x *= kTwoPi;                                   // -pi .. pi
    // fold to -pi/2..pi/2
    if (x > kPi * 0.5f)       x = kPi - x;
    else if (x < -kPi * 0.5f) x = -kPi - x;
    const float x2 = x * x;
    return x * (1.0f + x2 * (-0.16666667f + x2 * (0.0083333310f + x2 * -0.00019840874f)));
}

// Smooth saturators -----------------------------------------------------------
// Pade approximant; exact +-1 at |x| = 3 and monotonic up to there.
inline float fastTanh (float x) noexcept
{
    x = clampf (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Asymmetric "transistor" saturation: adds even harmonics (warmth).
inline float warmSat (float x, float drive) noexcept
{
    const float g = 1.0f + drive * 6.0f;
    const float bias = 0.12f * drive;
    const float y = fastTanh (g * x + bias) - fastTanh (bias);
    return y / fastTanh (g) ; // roughly unity gain at full scale
}

// Random --------------------------------------------------------------------------
struct Noise
{
    uint32_t s = 0x12345678u;
    explicit Noise (uint32_t seed = 0x12345678u) : s (seed ? seed : 1u) {}
    inline uint32_t nextU() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float white() noexcept    { return (float) (int32_t) nextU() * (1.0f / 2147483648.0f); }
    inline float uni() noexcept      { return (float) (nextU() >> 8) * (1.0f / 16777216.0f); }
};

// Topology-preserving-transform state variable filter (Zavalishin / Cytomic).
// Stable under fast modulation, cheap, gives LP/BP/HP simultaneously.
struct SVF
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    float ic1 = 0, ic2 = 0;
    float lp = 0, bp = 0, hp = 0;

    void set (float cutoffHz, float q, float sampleRate) noexcept
    {
        cutoffHz = clampf (cutoffHz, 10.0f, sampleRate * 0.49f);
        g  = std::tan (kPi * cutoffHz / sampleRate);
        k  = 1.0f / std::max (q, 0.05f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    inline void tick (float v0) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
    void reset() noexcept { ic1 = ic2 = lp = bp = hp = 0; }
};

// One-pole low-pass (also gives HP as x - lp).
struct OnePole
{
    float a = 0, z = 0;
    void set (float cutoffHz, float sampleRate) noexcept
    {
        a = 1.0f - std::exp (-kTwoPi * clampf (cutoffHz, 1.0f, sampleRate * 0.49f) / sampleRate);
    }
    inline float lp (float x) noexcept { z += a * (x - z); return z; }
    inline float hp (float x) noexcept { return x - lp (x); }
    void reset() noexcept { z = 0; }
};

struct DCBlocker
{
    float x1 = 0, y1 = 0, r = 0.9995f;
    void setup (float sampleRate) noexcept { r = 1.0f - (kTwoPi * 7.0f / sampleRate); }
    inline float tick (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() noexcept { x1 = y1 = 0; }
};

// Exponential decay envelope: value *= coef each sample.
struct ExpEnv
{
    float v = 0, coef = 0.999f;
    // time = seconds to fall by 60 dB
    void setTime (float seconds, float sampleRate) noexcept
    {
        coef = std::exp (-6.9077553f / (std::max (seconds, 0.0005f) * sampleRate));
    }
    inline float tick() noexcept { const float o = v; v *= coef; return o; }
    void trigger (float level = 1.0f) noexcept { v = level; }
};

inline float semitonesToRatio (float st) noexcept { return std::exp2 (st * (1.0f / 12.0f)); }

// Equal-power pan, p in -1..1
inline void panGains (float p, float& l, float& r) noexcept
{
    const float a = (clampf (p, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
    l = std::cos (a) * 1.41421356f * 0.7071f;
    r = std::sin (a) * 1.41421356f * 0.7071f;
}

inline float flushDenormal (float x) noexcept { return std::abs (x) < 1.0e-15f ? 0.0f : x; }
} // namespace dl
