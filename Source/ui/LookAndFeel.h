#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace dl::ui
{
namespace colours
{
    // warm light theme: beige / cream surfaces, warm grey ink, a touch of soft orange
    const juce::Colour bg        { 0xffe8dfd0 };   // beige
    const juce::Colour panel     { 0xfff1eadf };   // light cream
    const juce::Colour raised    { 0xfffaf6ef };   // cream
    const juce::Colour cell      { 0xffddd2c0 };   // empty step
    const juce::Colour cellAlt   { 0xffd4c7b3 };   // empty step, alternate beat group
    const juce::Colour line      { 0xffcbbda7 };
    const juce::Colour text      { 0xff3d3833 };   // warm charcoal grey
    const juce::Colour textDim   { 0xff857b70 };
    const juce::Colour textFaint { 0xffb0a492 };
    const juce::Colour accent    { 0xffe89a5f };   // soft orange, used sparingly
    const juce::Colour accentDim { 0xfff3cfae };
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
