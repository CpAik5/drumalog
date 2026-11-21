#include "LookAndFeel.h"

namespace dl::ui
{
juce::Font font (float height, bool bold)
{
    auto opts = juce::FontOptions().withHeight (height);
    if (bold) opts = opts.withStyle ("Bold");
    return juce::Font (opts);
}

DrumalogLookAndFeel::DrumalogLookAndFeel()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::TextButton::buttonColourId, raised);
    setColour (juce::TextButton::buttonOnColourId, text);
    setColour (juce::TextButton::textColourOffId, textDim);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::ComboBox::backgroundColourId, raised);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accentDim);
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::TooltipWindow::backgroundColourId, raised);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
}

void DrumalogLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, juce::Slider& s)
{
    using namespace colours;
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float stroke = std::max (2.0f, radius * 0.11f);
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const bool hot = s.isMouseOverOrDragging();

    // body
    g.setColour (raised);
    g.fillEllipse (c.x - radius * 0.72f, c.y - radius * 0.72f, radius * 1.44f, radius * 1.44f);

    // track
    juce::Path track;
    track.addCentredArc (c.x, c.y, radius - stroke * 0.5f, radius - stroke * 0.5f, 0.0f, startAngle, endAngle, true);
    g.setColour (line);
    g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, radius - stroke * 0.5f, radius - stroke * 0.5f, 0.0f,
                           std::min (from, angle), std::max (from, angle), true);
        g.setColour (hot ? text : text.withAlpha (0.85f));
        g.strokePath (arc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // pointer
    juce::Path p;
    const float len = radius * 0.5f;
    p.addRoundedRectangle (-stroke * 0.45f, -radius * 0.7f, stroke * 0.9f, len, stroke * 0.45f);
    g.setColour (text);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));

    if (hot)
    {
        g.setColour (accent);
        g.drawEllipse (c.x - radius * 0.72f, c.y - radius * 0.72f, radius * 1.44f, radius * 1.44f, 1.2f);
    }
}

void DrumalogLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                                bool highlighted, bool down)
{
    using namespace colours;
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const bool accentOn = (bool) b.getProperties().getWithDefault ("accentOn", false);
    juce::Colour fill = on ? (accentOn ? accent : text) : raised;
    if (! on && highlighted) fill = cellAlt;
    if (down) fill = fill.brighter (0.1f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 3.0f);
    if (! on)
    {
        g.setColour (highlighted ? textFaint : line);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
}

juce::Font DrumalogLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font (juce::jlimit (9.0f, 13.0f, h * 0.48f), true);
}

void DrumalogLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    using namespace colours;
    const bool on = b.getToggleState();
    const bool customOn = (bool) b.getProperties().getWithDefault ("accentOn", false);
    g.setColour (on ? (customOn ? text : bg) : (b.isEnabled() ? textDim.brighter (b.isOver() ? 0.6f : 0.0f) : textFaint));
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (2, 0), juce::Justification::centred, 1);
}

void DrumalogLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    using namespace colours;
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (raised);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.isMouseOver (true) ? textFaint : line);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 3.5f, ay - 1.5f, ax + 3.5f, ay - 1.5f, ax, ay + 2.5f);
    g.setColour (textDim);
    g.fillPath (arrow);
}

juce::Font DrumalogLookAndFeel::getComboBoxFont (juce::ComboBox& b) { return font (juce::jlimit (10.0f, 13.0f, b.getHeight() * 0.5f), true); }

void DrumalogLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 0, box.getWidth() - 22, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

void DrumalogLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (colours::panel);
    g.setColour (colours::line);
    g.drawRect (0, 0, w, h);
}

void DrumalogLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                             bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                             const juce::String& shortcut, const juce::Drawable*, const juce::Colour*)
{
    using namespace colours;
    if (isSeparator)
    {
        g.setColour (line);
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }
    auto r = area.reduced (2, 1);
    if (isHighlighted && isActive)
    {
        g.setColour (accentDim);
        g.fillRoundedRectangle (r.toFloat(), 2.0f);
    }
    g.setColour (isActive ? colours::text : textFaint);
    g.setFont (getPopupMenuFont());
    auto tr = r.reduced (20, 0);
    g.drawFittedText (text, tr, juce::Justification::centredLeft, 1);
    if (isTicked)
    {
        g.setColour (colours::text);
        g.fillEllipse ((float) r.getX() + 7.0f, (float) r.getCentreY() - 2.5f, 5.0f, 5.0f);
    }
    if (hasSubMenu)
    {
        juce::Path p;
        const float x = (float) r.getRight() - 10.0f, y = (float) r.getCentreY();
        p.addTriangle (x - 2, y - 4, x - 2, y + 4, x + 3, y);
        g.setColour (textDim);
        g.fillPath (p);
    }
    if (shortcut.isNotEmpty())
    {
        g.setColour (textDim);
        g.drawText (shortcut, tr, juce::Justification::centredRight);
    }
}

juce::Font DrumalogLookAndFeel::getPopupMenuFont() { return font (13.0f); }

void DrumalogLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    g.fillAll (colours::raised);
    g.setColour (colours::line);
    g.drawRect (0, 0, w, h);
    g.setColour (colours::text);
    g.setFont (font (12.0f));
    g.drawFittedText (text, 6, 0, w - 12, h, juce::Justification::centredLeft, 3);
}
} // namespace dl::ui
