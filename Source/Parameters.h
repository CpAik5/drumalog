#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace dl
{
constexpr int kNumVoices   = 12;
constexpr int kMaxSteps    = 64;
constexpr int kNumPatterns = 16;
constexpr int kNumAuxOuts  = 12;  // one dedicated stereo output per voice

enum VoiceIndex { Kick, Snare, Clap, Rim, ClosedHat, OpenHat, Shaker, TomLo, TomMid, TomHi, Bell, Perc };

struct VoiceDefaults
{
    float tune, decay, tone, snap, a, b, drive;
    int model;
    float levelDb, pan;
    int choke; // 0 = none, 1..3 = A..C
};

struct VoiceInfo
{
    const char* name;       // full name
    const char* shortName;  // grid label
    int midiNote;           // GM-ish default note
    juce::StringArray models;
    const char* toneLabel;
    const char* snapLabel;
    const char* aLabel;
    const char* bLabel;
    VoiceDefaults def;
};

const VoiceInfo& voiceInfo (int voice);
juce::String outputName (int index);   // 0 = "Main", 1..kNumAuxOuts = "<Voice> Out"
juce::StringArray outputNames();

// Parameter ID helpers ---------------------------------------------------------
juce::String vpid (int voice, const char* name);   // "v3_decay"

namespace ids
{
    // per voice suffixes
    inline constexpr const char* level = "level";
    inline constexpr const char* pan   = "pan";
    inline constexpr const char* tune  = "tune";
    inline constexpr const char* decay = "decay";
    inline constexpr const char* tone  = "tone";
    inline constexpr const char* snap  = "snap";
    inline constexpr const char* a     = "a";
    inline constexpr const char* b     = "b";
    inline constexpr const char* drive = "drive";
    inline constexpr const char* model = "model";
    inline constexpr const char* sendD = "senddly";
    inline constexpr const char* sendR = "sendrev";
    inline constexpr const char* choke = "choke";
    inline constexpr const char* out   = "out";
    inline constexpr const char* mute  = "mute";
    inline constexpr const char* solo  = "solo";

    // master
    inline constexpr const char* volume    = "m_volume";
    inline constexpr const char* swing     = "m_swing";
    inline constexpr const char* dynamics  = "m_dynamics";
    inline constexpr const char* analog    = "m_analog";
    inline constexpr const char* humanize  = "m_humanize";
    inline constexpr const char* duck      = "m_duck";
    inline constexpr const char* mdrive    = "m_drive";
    inline constexpr const char* low       = "m_low";
    inline constexpr const char* comp      = "m_comp";
    inline constexpr const char* filter    = "m_filter";
    inline constexpr const char* filterRes = "m_filterres";
    inline constexpr const char* dlyTime   = "m_dlytime";
    inline constexpr const char* dlyFb     = "m_dlyfb";
    inline constexpr const char* dlyTone   = "m_dlytone";
    inline constexpr const char* dlyReturn = "m_dlyret";
    inline constexpr const char* dlyPing   = "m_dlyping";
    inline constexpr const char* revSize   = "m_revsize";
    inline constexpr const char* revDamp   = "m_revdamp";
    inline constexpr const char* revReturn = "m_revret";
    inline constexpr const char* tempo     = "m_tempo";
    inline constexpr const char* rate      = "m_rate";
    inline constexpr const char* pattern   = "m_pattern";
    inline constexpr const char* switchQ   = "m_switchq";
    inline constexpr const char* fill      = "m_fill";
}

juce::StringArray delayTimeNames();
float delayTimeBeats (int index);   // in quarter notes
juce::StringArray rateNames();
float rateStepBeats (int index);    // quarter notes per step

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace dl
