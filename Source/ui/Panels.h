#pragma once
#include "LookAndFeel.h"
#include "../PluginProcessor.h"

namespace dl::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

struct Clipboard
{
    bool hasTrack = false, hasPattern = false;
    int trackLength = 16, trackRate = 0;
    std::array<uint32_t, kMaxSteps> track {};
    std::array<int, kNumVoices> patternLengths {}, patternRates {};
    std::array<std::array<uint32_t, kMaxSteps>, kNumVoices> pattern {};
};

// Rotary knob with label underneath; shows the value while hovered/dragged.
class Knob : public juce::Component
{
public:
    Knob();
    void attach (APVTS&, const juce::String& paramId, const juce::String& label, bool bipolar = false);
    void setLabel (const juce::String& l) { label = l; repaint(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    juce::Slider slider;
private:
    std::unique_ptr<APVTS::SliderAttachment> attachment;
    juce::RangedAudioParameter* param = nullptr;
    juce::String label;
};

// Small numeric box: drag vertically to change, click for an optional action.
class DragBox : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::String()> getText;
    std::function<void (int)> onStep;
    std::function<void()> onClick;
    std::function<void()> onDoubleClick;
    bool dim = false;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
private:
    float lastY = 0; bool moved = false;
};

// Left side of a sequencer row: name (select / audition), mute, solo.
class TrackHeader : public juce::Component
{
public:
    TrackHeader (DrumalogProcessor&, int voice);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void setSelected (bool s) { if (s != selected) { selected = s; repaint(); } }
    void tick(); // flash decay, called by the editor timer

    std::function<void (int)> onSelect;
private:
    DrumalogProcessor& proc;
    int voice;
    bool selected = false;
    float flash = 0.0f;
    int lastHits = 0;
    juce::TextButton mute { "M" }, solo { "S" };
    std::unique_ptr<APVTS::ButtonAttachment> muteAtt, soloAtt;
};

// Right side of a sequencer row: track length + track menu.
class TrackTail : public juce::Component
{
public:
    TrackTail (DrumalogProcessor&, int voice, Clipboard&);
    void resized() override;
    std::function<int()> getPattern;
    std::function<void()> onChanged;
private:
    void showMenu();
    void showRateMenu();
    DrumalogProcessor& proc;
    int voice;
    Clipboard& clip;
    DragBox rate, length;
    juce::TextButton menu { "..." };
    juce::Random rng;
};

// Sound editor for the selected voice.
class VoiceEditor : public juce::Component
{
public:
    explicit VoiceEditor (DrumalogProcessor&);
    void setVoice (int v);
    int getVoice() const noexcept { return voice; }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    DrumalogProcessor& proc;
    int voice = -1;
    std::array<Knob, 11> knobs;
    juce::ComboBox model, choke, output;
    std::unique_ptr<APVTS::ComboBoxAttachment> modelAtt, chokeAtt, outAtt;
    juce::Rectangle<int> titleArea;
};

// Master section with three pages.
class MasterPanel : public juce::Component
{
public:
    explicit MasterPanel (DrumalogProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void showPage (int p);
    DrumalogProcessor& proc;
    int page = 1;
    juce::TextButton tabs[3] { juce::TextButton ("GROOVE"), juce::TextButton ("BUS"), juce::TextButton ("FX") };
    std::array<Knob, 5> groove;
    std::array<Knob, 7> bus;
    std::array<Knob, 7> fx;
    juce::TextButton ping { "PING-PONG" };
    std::unique_ptr<APVTS::ButtonAttachment> pingAtt;
};

// 16 pattern slots.
class PatternSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    PatternSelector (DrumalogProcessor&, Clipboard&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    std::function<void()> onChanged;
private:
    juce::Rectangle<float> slot (int i) const;
    bool hasContent (int p) const;
    DrumalogProcessor& proc;
    Clipboard& clip;
    int lastPlaying = -1, lastRequested = -1;
    bool blink = false;
    int blinkCounter = 0;
};

class Meter : public juce::Component
{
public:
    explicit Meter (DrumalogProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void refresh() { repaint(); }
private:
    DrumalogProcessor& proc;
};
} // namespace dl::ui
