#pragma once
#include "Sequencer.h"

namespace dl
{
juce::StringArray factoryKitNames();
void applyFactoryKit (int index, juce::AudioProcessorValueTreeState& state);

juce::StringArray factoryPatternNames();
void loadFactoryPatterns (PatternBank& bank);

// Pattern generators used by the track menu
void euclid (PatternBank& bank, int pattern, int voice, int hits, int steps, int rotate);
void randomiseTrack (PatternBank& bank, int pattern, int voice, float density, juce::Random& rng);
void shiftTrack (PatternBank& bank, int pattern, int voice, int amount);
} // namespace dl
