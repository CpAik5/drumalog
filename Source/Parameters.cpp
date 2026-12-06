#include "Parameters.h"

namespace dl
{
const VoiceInfo& voiceInfo (int voice)
{
    //                 tune  dec   tone  snap  a     b     drive model level pan  choke
    static const std::array<VoiceInfo, kNumVoices> infos {{
        { "Kick",       "KICK",  36, { "Analog", "Punch", "Psy", "Dub", "Goa", "Techno", "Hard", "Plastic" }, "Tone",   "Click",  "Pitch",  "Sweep", {  0.0f, 0.55f, 0.75f, 0.35f, 0.55f, 0.35f, 0.25f, 0,  0.0f,  0.0f,  0 } },
        { "Snare",      "SNARE", 38, { "Analog", "Punch", "Tight", "Fat" }, "Tone",   "Snappy", "Body",   "Bend",  {  0.0f, 0.45f, 0.55f, 0.6f,  0.55f, 0.35f, 0.1f,  1, -3.0f,  0.0f,  0 } },
        { "Clap",       "CLAP",  39, { "Analog", "Big", "Tight", "Fat" },  "Bright", "Burst",  "Spread", "Tail",  {  0.0f, 0.4f,  0.45f, 0.6f,  0.5f,  0.55f, 0.05f, 0, -3.0f,  0.05f, 0 } },
        { "Rim",        "RIM",   37, { "Analog", "Wood", "Metal" },       "Tone",   "Click",  "Overtone","Clip", {  0.0f, 0.35f, 0.35f, 0.4f,  0.55f, 0.35f, 0.0f,  0, -6.0f, -0.15f, 0 } },
        { "Closed Hat", "CH",    42, { "Metal", "Noise", "Ring" },        "Tone",   "Snap",   "Metal",  "Color", {  0.0f, 0.45f, 0.6f,  0.4f,  0.7f,  0.25f, 0.0f,  0, -6.0f,  0.1f,  1 } },
        { "Open Hat",   "OH",    46, { "Metal", "Noise", "Ring" },        "Tone",   "Snap",   "Metal",  "Color", {  0.0f, 0.5f,  0.6f,  0.3f,  0.7f,  0.25f, 0.0f,  0, -8.0f,  0.1f,  1 } },
        { "Shaker",     "SHKR",  70, { "Shaker", "Tamb", "Cabasa" },      "Tone",   "Attack", "Grain",  "Reso",  {  0.0f, 0.3f,  0.55f, 0.55f, 0.35f, 0.25f, 0.0f,  0, -9.0f, -0.25f, 0 } },
        { "Low Tom",    "LT",    41, { "Analog", "Punch", "Electro" },    "Tone",   "Click",  "Bend",   "Skin",  {  0.0f, 0.5f,  0.55f, 0.3f,  0.3f,  0.25f, 0.05f, 0, -4.0f, -0.3f,  0 } },
        { "Mid Tom",    "MT",    45, { "Analog", "Punch", "Electro" },    "Tone",   "Click",  "Bend",   "Skin",  {  0.0f, 0.45f, 0.55f, 0.3f,  0.3f,  0.25f, 0.05f, 0, -4.0f,  0.0f,  0 } },
        { "High Tom",   "HT",    48, { "Analog", "Punch", "Electro" },    "Tone",   "Click",  "Bend",   "Skin",  {  0.0f, 0.4f,  0.55f, 0.3f,  0.3f,  0.25f, 0.05f, 0, -4.0f,  0.3f,  0 } },
        { "Bell",       "BELL",  56, { "808 Bell", "Agogo", "FM Metal" }, "Tone",   "Click",  "Detune", "Ring",  {  0.0f, 0.3f,  0.45f, 0.3f,  0.5f,  0.4f,  0.0f,  0, -9.0f,  0.2f,  0 } },
        { "Perc",       "PERC",  75, { "Zap", "FM", "Acid" },             "Ratio",  "Mod",    "Sweep",  "Time",  {  0.0f, 0.35f, 0.45f, 0.4f,  0.5f,  0.3f,  0.1f,  1, -8.0f, -0.2f,  0 } },
    }};
    return infos[(size_t) juce::jlimit (0, kNumVoices - 1, voice)];
}

juce::String vpid (int voice, const char* name) { return "v" + juce::String (voice) + "_" + name; }

juce::StringArray delayTimeNames() { return { "1/32", "1/16", "1/16 D", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2" }; }
float delayTimeBeats (int i)
{
    static const float beats[] = { 0.125f, 0.25f, 0.375f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
    return beats[juce::jlimit (0, 8, i)];
}

juce::StringArray rateNames() { return { "1/8", "1/16", "1/16 T", "1/32" }; }
float rateStepBeats (int i)
{
    static const float beats[] = { 0.5f, 0.25f, 1.0f / 6.0f, 0.125f };
    return beats[juce::jlimit (0, 3, i)];
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + "%"; });
    const auto db  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= -59.9f ? String ("-inf") : String (v, 1) + " dB"; });
    const auto st  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " st"; });
    const auto panA = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
    {
        const int p = juce::roundToInt (v * 100.0f);
        return p == 0 ? String ("C") : (p < 0 ? "L" + String (-p) : "R" + String (p));
    });

    for (int v = 0; v < kNumVoices; ++v)
    {
        const auto& info = voiceInfo (v);
        const auto& d = info.def;
        auto group = std::make_unique<AudioProcessorParameterGroup> ("voice" + String (v), info.name, "|");
        const String n = String (info.name) + " ";
        auto addF = [&] (const char* id, const String& name, NormalisableRange<float> r, float def, const AudioParameterFloatAttributes& at)
        {
            group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { vpid (v, id), 1 }, n + name, r, def, at));
        };
        NormalisableRange<float> levelRange (-60.0f, 6.0f, 0.1f);
        levelRange.setSkewForCentre (-12.0f);
        addF (ids::level, "Level", levelRange, d.levelDb, db);
        addF (ids::pan,   "Pan",   { -1.0f, 1.0f, 0.01f }, d.pan, panA);
        addF (ids::tune,  "Tune",  { -24.0f, 24.0f, 0.01f }, d.tune, st);
        addF (ids::decay, "Decay", { 0.0f, 1.0f, 0.001f }, d.decay, pct);
        addF (ids::tone,  info.toneLabel, { 0.0f, 1.0f, 0.001f }, d.tone, pct);
        addF (ids::snap,  info.snapLabel, { 0.0f, 1.0f, 0.001f }, d.snap, pct);
        addF (ids::a,     info.aLabel,    { 0.0f, 1.0f, 0.001f }, d.a, pct);
        addF (ids::b,     info.bLabel,    { 0.0f, 1.0f, 0.001f }, d.b, pct);
        addF (ids::drive, "Drive", { 0.0f, 1.0f, 0.001f }, d.drive, pct);
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { vpid (v, ids::model), 1 }, n + "Model", info.models, d.model));
        addF (ids::sendD, "Delay Send",  { 0.0f, 1.0f, 0.001f }, 0.0f, pct);
        addF (ids::sendR, "Reverb Send", { 0.0f, 1.0f, 0.001f }, 0.0f, pct);
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { vpid (v, ids::choke), 1 }, n + "Choke", StringArray { "Off", "A", "B", "C" }, d.choke));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { vpid (v, ids::out), 1 }, n + "Output", outputNames(), 0));
        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { vpid (v, ids::mute), 1 }, n + "Mute", false));
        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { vpid (v, ids::solo), 1 }, n + "Solo", false));
        layout.add (std::move (group));
    }

    auto master = std::make_unique<AudioProcessorParameterGroup> ("master", "Master", "|");
    auto addM = [&] (const char* id, const String& name, NormalisableRange<float> r, float def, const AudioParameterFloatAttributes& at)
    {
        master->addChild (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, at));
    };
    NormalisableRange<float> volRange (-60.0f, 6.0f, 0.1f);
    volRange.setSkewForCentre (-12.0f);
    addM (ids::volume,   "Master Volume", volRange, -4.0f, db);
    addM (ids::swing,    "Swing", { 50.0f, 75.0f, 0.1f }, 50.0f,
          AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + "%"; }));
    addM (ids::dynamics, "Dynamics",  { 0.0f, 1.0f, 0.001f }, 0.6f, pct);
    addM (ids::analog,   "Analog Drift", { 0.0f, 1.0f, 0.001f }, 0.35f, pct);
    addM (ids::humanize, "Humanize",  { 0.0f, 1.0f, 0.001f }, 0.0f, pct);
    addM (ids::duck,     "Kick Duck", { 0.0f, 1.0f, 0.001f }, 0.0f, pct);
    addM (ids::mdrive,   "Tape Drive", { 0.0f, 1.0f, 0.001f }, 0.25f, pct);
    addM (ids::low,      "Low End",   { 0.0f, 1.0f, 0.001f }, 0.3f, pct);
    addM (ids::comp,     "Glue",      { 0.0f, 1.0f, 0.001f }, 0.3f, pct);
    addM (ids::filter,   "Filter",    { -1.0f, 1.0f, 0.001f }, 0.0f,
          AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
          {
              if (std::abs (v) < 0.01f) return String ("Off");
              return (v < 0 ? "LP " : "HP ") + String (juce::roundToInt (std::abs (v) * 100.0f)) + "%";
          }));
    addM (ids::filterRes, "Filter Reso", { 0.0f, 1.0f, 0.001f }, 0.3f, pct);
    master->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::dlyTime, 1 }, "Delay Time", delayTimeNames(), 5));
    addM (ids::dlyFb,     "Delay Feedback", { 0.0f, 0.97f, 0.001f }, 0.5f, pct);
    addM (ids::dlyTone,   "Delay Tone",     { 0.0f, 1.0f, 0.001f }, 0.45f, pct);
    addM (ids::dlyReturn, "Delay Return",   { 0.0f, 1.0f, 0.001f }, 0.6f, pct);
    master->addChild (std::make_unique<AudioParameterBool> (ParameterID { ids::dlyPing, 1 }, "Delay Ping-Pong", true));
    addM (ids::revSize,   "Reverb Size",    { 0.0f, 1.0f, 0.001f }, 0.55f, pct);
    addM (ids::revDamp,   "Reverb Damping", { 0.0f, 1.0f, 0.001f }, 0.5f, pct);
    addM (ids::revReturn, "Reverb Return",  { 0.0f, 1.0f, 0.001f }, 0.5f, pct);
    addM (ids::tempo,     "Internal Tempo", { 60.0f, 200.0f, 0.1f }, 135.0f,
          AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " BPM"; }));
    master->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::rate, 1 }, "Step Rate", rateNames(), 1));
    master->addChild (std::make_unique<AudioParameterInt> (ParameterID { ids::pattern, 1 }, "Pattern", 1, kNumPatterns, 1));
    master->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::switchQ, 1 }, "Pattern Switch", StringArray { "Beat", "Bar", "Pattern End" }, 1));
    master->addChild (std::make_unique<AudioParameterBool> (ParameterID { ids::fill, 1 }, "Fill", false));
    layout.add (std::move (master));
    return layout;
}
juce::String outputName (int index)
{
    if (index <= 0) return "Main";
    return juce::String (voiceInfo (juce::jlimit (0, kNumVoices - 1, index - 1)).name) + " Out";
}

juce::StringArray outputNames()
{
    juce::StringArray names;
    for (int i = 0; i <= kNumAuxOuts; ++i) names.add (outputName (i));
    return names;
}
} // namespace dl
