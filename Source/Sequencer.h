#pragma once
#include "Parameters.h"
#include <atomic>
#include <cstdint>

namespace dl
{
// A step is packed into 32 bits so it can be stored in a std::atomic and
// shared lock-free between the editor and the audio thread.
//   bits 0-6   velocity   (0 = off, 1..127)
//   bits 7-13  probability (0..100 %)
//   bits 14-15 ratchet - 1 (1..4 hits)
//   bits 16-19 condition
//   bits 20-26 nudge + 64  (-50..+50 % of a step)
namespace step
{
    inline int vel (uint32_t s) noexcept     { return (int) (s & 127u); }
    inline int prob (uint32_t s) noexcept    { return (int) ((s >> 7) & 127u); }
    inline int ratchet (uint32_t s) noexcept { return (int) ((s >> 14) & 3u) + 1; }
    inline int cond (uint32_t s) noexcept    { return (int) ((s >> 16) & 15u); }
    inline int nudge (uint32_t s) noexcept   { return (int) ((s >> 20) & 127u) - 64; }

    inline uint32_t make (int vel, int prob = 100, int ratchet = 1, int cond = 0, int nudge = 0) noexcept
    {
        return  (uint32_t) juce::jlimit (0, 127, vel)
             | ((uint32_t) juce::jlimit (0, 100, prob) << 7)
             | ((uint32_t) (juce::jlimit (1, 4, ratchet) - 1) << 14)
             | ((uint32_t) juce::jlimit (0, 15, cond) << 16)
             | ((uint32_t) (juce::jlimit (-50, 50, nudge) + 64) << 20);
    }
    inline uint32_t withVel (uint32_t s, int v) noexcept     { return make (v, prob (s), ratchet (s), cond (s), nudge (s)); }
    inline uint32_t withProb (uint32_t s, int p) noexcept    { return make (vel (s), p, ratchet (s), cond (s), nudge (s)); }
    inline uint32_t withRatchet (uint32_t s, int r) noexcept { return make (vel (s), prob (s), r, cond (s), nudge (s)); }
    inline uint32_t withCond (uint32_t s, int c) noexcept    { return make (vel (s), prob (s), ratchet (s), c, nudge (s)); }
    inline uint32_t withNudge (uint32_t s, int n) noexcept   { return make (vel (s), prob (s), ratchet (s), cond (s), n); }

    constexpr uint32_t empty = 100u << 7 | 64u << 20; // off, prob 100, nudge 0

    enum Condition { Always, FillOnly, NotFill, OneOfTwo, TwoOfTwo, OneOfFour, TwoOfFour, ThreeOfFour, FourOfFour, NumConditions };
    const char* conditionName (int c);
    constexpr int defaultVelocity = 100;
    constexpr int accentVelocity  = 127;
}

// Per-track step rate. 0 follows the global Step Rate; the others are fixed
// note values, so e.g. hats can run in 1/32 while the kick stays in 1/4.
namespace trackrate
{
    constexpr int kNum = 9;   // Global, 1/2, 1/4, 1/4 T, 1/8, 1/8 T, 1/16, 1/16 T, 1/32
    const char* name (int r);       // "1/16", "1/8 T", ... ("GLOBAL" for 0)
    double beats (int r, double globalStepBeats) noexcept;   // step length in quarter notes
    bool isTriplet (double stepBeats) noexcept;
}

struct Pattern
{
    std::atomic<uint32_t> steps[kNumVoices][kMaxSteps];
    std::atomic<int> length[kNumVoices];
    std::atomic<int> rate[kNumVoices];   // trackrate index, 0 = global
    Pattern() { clear(); }
    void clear() noexcept;
    int maxLength() const noexcept;
};

class PatternBank
{
public:
    Pattern& operator[] (int i) noexcept             { return patterns[(size_t) juce::jlimit (0, kNumPatterns - 1, i)]; }
    const Pattern& operator[] (int i) const noexcept { return patterns[(size_t) juce::jlimit (0, kNumPatterns - 1, i)]; }

    uint32_t get (int p, int v, int s) const noexcept { return (*this)[p].steps[v][s].load (std::memory_order_relaxed); }
    void set (int p, int v, int s, uint32_t val) noexcept { (*this)[p].steps[v][s].store (val, std::memory_order_relaxed); }
    int length (int p, int v) const noexcept { return (*this)[p].length[v].load (std::memory_order_relaxed); }
    void setLength (int p, int v, int len) noexcept { (*this)[p].length[v].store (juce::jlimit (1, kMaxSteps, len), std::memory_order_relaxed); }
    int rate (int p, int v) const noexcept { return (*this)[p].rate[v].load (std::memory_order_relaxed); }
    void setRate (int p, int v, int r) noexcept { (*this)[p].rate[v].store (juce::jlimit (0, trackrate::kNum - 1, r), std::memory_order_relaxed); }

    void copyPattern (int from, int to) noexcept;
    void copyTrack (int fromP, int fromV, int toP, int toV) noexcept;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

private:
    std::array<Pattern, kNumPatterns> patterns;
};

struct SeqEvent
{
    int offset;   // sample offset in block
    int voice;
    float velocity; // 0..1
};

struct TransportState
{
    bool playing = false;
    double ppq = 0.0;   // position at block start (quarter notes)
    double bpm = 120.0;
};

struct SeqSettings
{
    int requestedPattern = 0;
    int switchMode = 1; // 0 beat, 1 bar, 2 pattern end
    float stepBeats = 0.25f;
    float swing = 0.5f; // 0.5 .. 0.75
    float humanize = 0.0f;
    bool fill = false;
};

class SequencerEngine
{
public:
    static constexpr int kMaxEvents = 512;

    SequencerEngine() { reset(); }

    void reset() noexcept;

    // Generates the trigger events for one block. Returns number of events.
    int process (const TransportState& t, const SeqSettings& s, const PatternBank& bank,
                 int numSamples, double sampleRate, SeqEvent* events) noexcept;

    // Live recording: write a hit at the step nearest to ppq.
    void recordHit (PatternBank& bank, int voice, double ppq, int velocity) const noexcept;

    int getPlayingPattern() const noexcept { return curPattern; }

    // For the UI
    std::atomic<int> uiStep[kNumVoices];
    std::atomic<int> uiPlayingPattern { 0 };
    std::atomic<bool> uiRunning { false };

private:
    struct Slot { int pattern = 0; int64_t start = 0; };
    Slot prev, cur;
    int64_t curFrom = 0;        // first step that uses `cur`
    int64_t pendingSwitch = -1; // step at which requested pattern takes over
    int pendingPattern = 0;
    int curPattern = 0;
    bool wasPlaying = false;
    float lastStepBeats = 0.25f;
    double lastP1 = -1.0e9;

    int64_t boundaryStep (int64_t fromStep, const SeqSettings& s, const PatternBank& bank) const noexcept;
    const Slot& slotAt (double beat, double L) const noexcept { return beat >= (double) curFrom * L ? cur : prev; }
};
} // namespace dl
