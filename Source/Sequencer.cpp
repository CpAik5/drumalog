#include "Sequencer.h"
#include <cmath>
#include <climits>

namespace dl
{
const char* step::conditionName (int c)
{
    static const char* names[] = { "ALWAYS", "FILL", "!FILL", "1:2", "2:2", "1:4", "2:4", "3:4", "4:4" };
    return names[juce::jlimit (0, (int) NumConditions - 1, c)];
}

// ---------------------------------------------------------------------------
const char* trackrate::name (int r)
{
    static const char* names[] = { "GLOBAL", "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
    return names[juce::jlimit (0, kNum - 1, r)];
}

double trackrate::beats (int r, double globalStepBeats) noexcept
{
    static const double b[] = { 0.0, 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return r <= 0 || r >= kNum ? globalStepBeats : b[r];
}

bool trackrate::isTriplet (double stepBeats) noexcept
{
    const double x = stepBeats * 32.0;
    return std::abs (x - std::round (x)) > 1.0e-6;
}

// ---------------------------------------------------------------------------
void Pattern::clear() noexcept
{
    for (int v = 0; v < kNumVoices; ++v)
    {
        length[v].store (16, std::memory_order_relaxed);
        rate[v].store (0, std::memory_order_relaxed);
        for (int s = 0; s < kMaxSteps; ++s)
            steps[v][s].store (step::empty, std::memory_order_relaxed);
    }
}

int Pattern::maxLength() const noexcept
{
    int m = 1;
    for (int v = 0; v < kNumVoices; ++v) m = std::max (m, length[v].load (std::memory_order_relaxed));
    return m;
}

void PatternBank::copyPattern (int from, int to) noexcept
{
    if (from == to) return;
    for (int v = 0; v < kNumVoices; ++v) copyTrack (from, v, to, v);
}

void PatternBank::copyTrack (int fromP, int fromV, int toP, int toV) noexcept
{
    setLength (toP, toV, length (fromP, fromV));
    setRate (toP, toV, rate (fromP, fromV));
    for (int s = 0; s < kMaxSteps; ++s) set (toP, toV, s, get (fromP, fromV, s));
}

juce::ValueTree PatternBank::toValueTree() const
{
    juce::ValueTree tree ("PATTERNS");
    for (int p = 0; p < kNumPatterns; ++p)
    {
        juce::ValueTree pt ("PAT");
        pt.setProperty ("i", p, nullptr);
        for (int v = 0; v < kNumVoices; ++v)
        {
            int last = -1;
            for (int s = 0; s < kMaxSteps; ++s)
                if (get (p, v, s) != step::empty) last = s;
            juce::String str = juce::String (length (p, v));
            if (rate (p, v) != 0) str << "@" << rate (p, v);
            str << "|";
            for (int s = 0; s <= last; ++s)
            {
                if (s > 0) str << ",";
                str << juce::String::toHexString ((int) get (p, v, s));
            }
            pt.setProperty ("t" + juce::String (v), str, nullptr);
        }
        tree.appendChild (pt, nullptr);
    }
    return tree;
}

void PatternBank::fromValueTree (const juce::ValueTree& tree)
{
    if (! tree.hasType ("PATTERNS")) return;
    for (auto pt : tree)
    {
        const int p = pt.getProperty ("i", -1);
        if (p < 0 || p >= kNumPatterns) continue;
        patterns[(size_t) p].clear();
        for (int v = 0; v < kNumVoices; ++v)
        {
            const juce::String str = pt.getProperty ("t" + juce::String (v)).toString();
            if (str.isEmpty()) continue;
            const juce::String head = str.upToFirstOccurrenceOf ("|", false, false);
            setLength (p, v, head.getIntValue());
            if (head.contains ("@")) setRate (p, v, head.fromFirstOccurrenceOf ("@", false, false).getIntValue());
            juce::StringArray toks;
            toks.addTokens (str.fromFirstOccurrenceOf ("|", false, false), ",", "");
            for (int s = 0; s < std::min (toks.size(), kMaxSteps); ++s)
                if (toks[s].isNotEmpty())
                    set (p, v, s, (uint32_t) toks[s].getHexValue32());
        }
    }
}

// ---------------------------------------------------------------------------
namespace
{
    inline int64_t floorDiv (int64_t a, int64_t b) noexcept { int64_t q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }
    inline int64_t posMod (int64_t a, int64_t b) noexcept   { int64_t m = a % b; return m < 0 ? m + b : m; }

    inline uint32_t hash (int64_t k, int v, uint32_t salt) noexcept
    {
        uint64_t x = (uint64_t) k * 0x9E3779B97F4A7C15ull ^ (uint64_t) (v + 1) * 0xC2B2AE3D27D4EB4Full ^ salt;
        x ^= x >> 33; x *= 0xff51afd7ed558ccdull;
        x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ull;
        x ^= x >> 33;
        return (uint32_t) x;
    }

    bool conditionPasses (int cond, int64_t loop, bool fill) noexcept
    {
        switch (cond)
        {
            case step::FillOnly:    return fill;
            case step::NotFill:     return ! fill;
            case step::OneOfTwo:    return posMod (loop, 2) == 0;
            case step::TwoOfTwo:    return posMod (loop, 2) == 1;
            case step::OneOfFour:   return posMod (loop, 4) == 0;
            case step::TwoOfFour:   return posMod (loop, 4) == 1;
            case step::ThreeOfFour: return posMod (loop, 4) == 2;
            case step::FourOfFour:  return posMod (loop, 4) == 3;
            default:                return true;
        }
    }
}

void SequencerEngine::reset() noexcept
{
    prev = cur = {};
    curFrom = LLONG_MIN / 4;
    pendingSwitch = -1;
    wasPlaying = false;
    for (auto& s : uiStep) s.store (-1);
}

int64_t SequencerEngine::boundaryStep (int64_t fromStep, const SeqSettings& s, const PatternBank& bank) const noexcept
{
    int64_t q, origin = 0;
    if (s.switchMode == 0)      q = std::max<int64_t> (1, (int64_t) std::llround (1.0 / s.stepBeats));
    else if (s.switchMode == 1) q = std::max<int64_t> (1, (int64_t) std::llround (4.0 / s.stepBeats));
    else
    {
        // pattern end: the longest track, measured in time (tracks may run at different rates)
        double beats = 0.0;
        const Pattern& pat = bank[cur.pattern];
        for (int v = 0; v < kNumVoices; ++v)
            beats = std::max (beats, pat.length[v].load (std::memory_order_relaxed)
                                         * trackrate::beats (pat.rate[v].load (std::memory_order_relaxed), s.stepBeats));
        q = std::max<int64_t> (1, (int64_t) std::ceil (beats / s.stepBeats - 1.0e-9));
        origin = cur.start;
    }
    const int64_t rel = fromStep - origin;
    return origin + floorDiv (rel + q - 1, q) * q;
}

int SequencerEngine::process (const TransportState& t, const SeqSettings& s, const PatternBank& bank,
                              int numSamples, double sampleRate, SeqEvent* events) noexcept
{
    const double L = s.stepBeats;

    if (! t.playing)
    {
        wasPlaying = false;
        curPattern = s.requestedPattern;
        cur = prev = { curPattern, 0 };
        pendingSwitch = -1;
        uiRunning.store (false);
        uiPlayingPattern.store (curPattern);
        for (auto& st : uiStep) st.store (-1, std::memory_order_relaxed);
        return 0;
    }

    const double ppqPerSample = t.bpm / (60.0 * sampleRate);
    const double p0 = t.ppq;
    const double p1 = p0 + numSamples * ppqPerSample;

    const bool relocated = std::abs (p0 - lastP1) > L * 0.5;
    if (! wasPlaying || std::abs (L - (double) lastStepBeats) > 1.0e-6)
    {
        cur = prev = { s.requestedPattern, 0 };
        curPattern = cur.pattern;
        curFrom = LLONG_MIN / 4;
        pendingSwitch = -1;
        wasPlaying = true;
        lastStepBeats = (float) L;
    }
    else if (relocated)
    {
        curFrom = LLONG_MIN / 4; // host jumped/looped: forget the "previous" slot
    }
    lastP1 = p1;

    if (s.requestedPattern != cur.pattern)
    {
        if (pendingSwitch < 0 || pendingPattern != s.requestedPattern)
        {
            const int64_t from = (int64_t) std::ceil (p0 / L - 1.0e-9);
            pendingSwitch = boundaryStep (from, s, bank);
            pendingPattern = s.requestedPattern;
        }
    }
    else pendingSwitch = -1;

    // Apply a pattern switch that falls inside this block up-front: from here on
    // the slot for any time is chosen by comparing it with the switch point.
    const int64_t kEnd = (int64_t) std::floor (p1 / L) + 1;
    if (pendingSwitch >= 0 && pendingSwitch <= kEnd)
    {
        prev = cur;
        cur = { pendingPattern, pendingSwitch };
        curFrom = pendingSwitch;
        curPattern = cur.pattern;
        pendingSwitch = -1;
    }
    const double switchBeat = (double) curFrom * L;
    const double swingAmt = 2.0 * juce::jlimit (0.5, 0.75, (double) s.swing) - 1.0;
    int n = 0;

    for (int v = 0; v < kNumVoices; ++v)
    {
        for (int slotIdx = 0; slotIdx < 2; ++slotIdx)
        {
            const Slot& sl = slotIdx == 0 ? prev : cur;
            const double winLo = slotIdx == 0 ? -1.0e300 : switchBeat;
            const double winHi = slotIdx == 0 ? switchBeat : 1.0e300;
            if (winHi <= p0 - 4.0 || winLo >= p1 + 4.0) continue;

            const Pattern& pat = bank[sl.pattern];
            const double Lv = trackrate::beats (pat.rate[v].load (std::memory_order_relaxed), L);
            const int len = std::max (1, pat.length[v].load (std::memory_order_relaxed));
            const double origin = (double) sl.start * L;
            const bool swingable = ! trackrate::isTriplet (Lv);
            const int64_t jStart = (int64_t) std::floor ((p0 - origin) / Lv) - 2;
            const int64_t jEnd   = (int64_t) std::floor ((p1 - origin) / Lv) + 1;

            for (int64_t j = jStart; j <= jEnd; ++j)
            {
                double base = origin + (double) j * Lv;
                if (base < winLo || base >= winHi) continue;
                if (swingable && posMod (j, 2) == 1) base += swingAmt * Lv;

                const int idx = (int) posMod (j, len);
                const uint32_t st = pat.steps[v][idx].load (std::memory_order_relaxed);
                const int vel = step::vel (st);
                if (vel == 0) continue;
                if (! conditionPasses (step::cond (st), floorDiv (j, len), s.fill)) continue;

                const int64_t key = j * 64 + sl.start;   // deterministic per step
                const int r = step::ratchet (st);
                const double start = base + step::nudge (st) * 0.01 * Lv;
                bool rolled = false, passes = true;
                for (int rj = 0; rj < r; ++rj)
                {
                    const double tj = start + rj * (Lv / r);
                    if (tj < p0 || tj >= p1) continue;
                    if (! rolled)
                    {
                        rolled = true;
                        const int prob = step::prob (st);
                        passes = prob >= 100 || (int) (hash (key, v, 0xA5A5u) % 100u) < prob;
                    }
                    if (! passes || n >= kMaxEvents) break;

                    float velocity = (float) vel / 127.0f;
                    if (rj > 0) velocity *= 0.85f;
                    if (s.humanize > 0.0f)
                    {
                        const float rnd = (float) (hash (key, v * 8 + rj, 0x5EEDu) & 0xFFFF) / 65535.0f * 2.0f - 1.0f;
                        velocity *= 1.0f + rnd * 0.3f * s.humanize;
                    }
                    const int offset = juce::jlimit (0, numSamples - 1, (int) ((tj - p0) / ppqPerSample));
                    events[n++] = { offset, v, juce::jlimit (0.0f, 1.0f, velocity) };
                }
            }
        }
    }

    // Sort events by offset (insertion sort: n is tiny)
    for (int i = 1; i < n; ++i)
    {
        const SeqEvent e = events[i];
        int j = i - 1;
        while (j >= 0 && events[j].offset > e.offset) { events[j + 1] = events[j]; --j; }
        events[j + 1] = e;
    }

    // UI feedback
    const double now = p1 - 1.0e-9;
    const Slot& sl = slotAt (now, L);
    for (int v = 0; v < kNumVoices; ++v)
    {
        const Pattern& pat = bank[sl.pattern];
        const double Lv = trackrate::beats (pat.rate[v].load (std::memory_order_relaxed), L);
        const int len = std::max (1, pat.length[v].load (std::memory_order_relaxed));
        const int64_t j = (int64_t) std::floor ((now - (double) sl.start * L) / Lv);
        uiStep[v].store ((int) posMod (j, len), std::memory_order_relaxed);
    }
    uiPlayingPattern.store (sl.pattern);
    uiRunning.store (true);
    return n;
}

void SequencerEngine::recordHit (PatternBank& bank, int voice, double ppq, int velocity) const noexcept
{
    const double L = lastStepBeats;
    const double Lv = trackrate::beats (bank.rate (cur.pattern, voice), L);
    const int64_t j = (int64_t) std::llround ((ppq - (double) cur.start * L) / Lv);
    const int len = std::max (1, bank.length (cur.pattern, voice));
    const int idx = (int) posMod (j, len);
    const uint32_t old = bank.get (cur.pattern, voice, idx);
    bank.set (cur.pattern, voice, idx, step::withVel (old, juce::jlimit (1, 127, velocity)));
}
} // namespace dl
