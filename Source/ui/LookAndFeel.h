#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace dl::ui
{
namespace colours
{
    const juce::Colour bg        { 0xff000000 };
    const juce::Colour panel     { 0xff0a0a0c };
    const juce::Colour raised    { 0xff131316 };
    const juce::Colour cell      { 0xff151518 };
    const juce::Colour cellAlt   { 0xff1c1c20 };
    const juce::Colour line      { 0xff222227 };
    const juce::Colour text      { 0xffffffff };
    const juce::Colour textDim   { 0xff8c8c94 };
    const juce::Colour textFaint { 0xff4a4a52 };
    const juce::Colour accent    { 0xff2a4bc4 };   // dark blue, used sparingly
    const juce::Colour accentDim { 0xff14275e };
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
