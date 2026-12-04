#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace dl::ui
{
namespace colours
{
    // warm light theme: beige / cream surfaces, warm grey ink, soft orange highlights
    const juce::Colour bg        { 0xffe4d5bd };   // beige
    const juce::Colour panel     { 0xfff5ede0 };   // light cream
    const juce::Colour raised    { 0xfffffaf1 };   // cream
    const juce::Colour cell      { 0xffd3c1a5 };   // empty step
    const juce::Colour cellAlt   { 0xffc7b394 };   // empty step, alternate beat group
    const juce::Colour line      { 0xffad987a };
    const juce::Colour text      { 0xff24201c };   // warm charcoal
    const juce::Colour textDim   { 0xff6a5f52 };   // warm grey
    const juce::Colour textFaint { 0xff9c8c77 };
    const juce::Colour accent    { 0xffe5762a };   // orange
    const juce::Colour accentDim { 0xfff5bf8f };   // light orange
}

namespace metrics
{
    constexpr float radius     = 7.0f;   // buttons, boxes, combos
    constexpr float cellRadius = 6.0f;   // sequencer steps
    constexpr float panelRadius = 14.0f;
    constexpr float lineW      = 1.6f;
}

juce::Font font (float height, bool bold = false);

class DrumalogLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DrumalogLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
};
} // namespace dl::ui
