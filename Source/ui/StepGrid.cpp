#include "StepGrid.h"

namespace dl::ui
{
namespace
{
    constexpr int kCols = 16;
    constexpr float kGap = 3.0f;
    constexpr float kGroupGap = 7.0f;
}

StepGrid::StepGrid (DrumalogProcessor& p) : proc (p)
{
    lastStep.fill (-2);
    setTooltip ("Click: toggle step  |  Drag: paint  |  Drag up/down on a step: value  |  Right-click: accent  |  Wheel: fine adjust");
}

juce::Rectangle<float> StepGrid::cellBounds (int row, int col) const
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float cellW = (w - kGap * (kCols - 1) - (kGroupGap - kGap) * 3) / kCols;
    const float rowH = h / kNumVoices;
    const float x = col * (cellW + kGap) + (col / 4) * (kGroupGap - kGap);
    return { x, row * rowH + 1.5f, cellW, rowH - 3.0f };
}

bool StepGrid::cellAt (juce::Point<float> p, int& row, int& col) const
{
    row = juce::jlimit (0, kNumVoices - 1, (int) (p.y / ((float) getHeight() / kNumVoices)));
    for (int c = 0; c < kCols; ++c)
    {
        auto r = cellBounds (row, c).expanded (kGap * 0.5f + 1.0f, 2.0f);
        if (p.x >= r.getX() && p.x < r.getRight()) { col = c; return p.y >= 0 && p.y < (float) getHeight(); }
    }
    return false;
}

void StepGrid::refresh()
{
    const bool running = proc.seq.uiRunning.load();
    const int playing = proc.seq.uiPlayingPattern.load();
    bool changed = running != lastRunning || playing != lastPlayingPattern;
    for (int v = 0; v < kNumVoices; ++v)
    {
        const int s = proc.seq.uiStep[v].load();
        if (s != lastStep[(size_t) v]) { lastStep[(size_t) v] = s; changed = true; }
    }
    lastRunning = running;
    lastPlayingPattern = playing;
    if (changed) repaint();
}

void StepGrid::paint (juce::Graphics& g)
{
    using namespace colours;
    const bool showPlayhead = lastRunning && lastPlayingPattern == pattern;
    g.setFont (font (10.0f, true));

    for (int row = 0; row < kNumVoices; ++row)
    {
        const int len = trackLen (row);
        for (int col = 0; col < kCols; ++col)
        {
            const int st = page * kCols + col;
            auto r = cellBounds (row, col);
            const bool inRange = st < len;
            const uint32_t s = get (row, st);
            const int vel = step::vel (s);
            const bool isPlayhead = showPlayhead && lastStep[(size_t) row] == st;
            const bool hovered = row == hoverRow && col == hoverCol;

            if (! inRange)
            {
                g.setColour (panel);
                g.fillRoundedRectangle (r, metrics::cellRadius);
                continue;
            }

            juce::Colour base = ((col / 4) % 2 == 0) ? cell : cellAlt;
            if (hovered) base = base.darker (0.06f);
            g.setColour (base);
            g.fillRoundedRectangle (r, metrics::cellRadius);

            if (vel > 0)
            {
                const float level = (float) vel / 127.0f;
                juce::Colour on = mode == EditMode::Velocity ? cell.interpolatedWith (accent, 0.3f + 0.7f * level) : accent.withAlpha (0.6f);

                if (mode == EditMode::Velocity)
                {
                    g.setColour (on);
                    g.fillRoundedRectangle (r, metrics::cellRadius);
                    if (vel >= 120) // accent marker
                    {
                        g.setColour (text);
                        g.fillRect (r.getX() + 3.0f, r.getY() + 3.0f, r.getWidth() - 6.0f, 2.0f);
                    }
                    // attribute hints
                    if (step::prob (s) < 100)
                    {
                        g.setColour (raised.withAlpha (0.85f));
                        g.fillEllipse (r.getRight() - 7.0f, r.getY() + 3.0f, 4.0f, 4.0f);
                    }
                    if (step::ratchet (s) > 1)
                    {
                        g.setColour (raised.withAlpha (0.85f));
                        for (int i = 0; i < step::ratchet (s); ++i)
                            g.fillRect (r.getX() + 4.0f + i * 4.0f, r.getBottom() - 6.0f, 2.0f, 3.0f);
                    }
                    if (step::cond (s) != 0)
                    {
                        juce::Path t;
                        t.addTriangle (r.getRight(), r.getBottom() - 8.0f, r.getRight(), r.getBottom(), r.getRight() - 8.0f, r.getBottom());
                        g.setColour (text);
                        g.fillPath (t);
                    }
                }
                else if (mode == EditMode::Probability)
                {
                    g.setColour (text.withAlpha (0.18f));
                    g.fillRoundedRectangle (r, metrics::cellRadius);
                    const float p = step::prob (s) / 100.0f;
                    g.setColour (text.withAlpha (0.9f));
                    g.fillRoundedRectangle (r.withTop (r.getBottom() - r.getHeight() * p), metrics::cellRadius);
                    g.setColour (p > 0.55f ? raised : text);
                    g.drawText (juce::String (step::prob (s)), r, juce::Justification::centred);
                }
                else if (mode == EditMode::Ratchet)
                {
                    g.setColour (on);
                    g.fillRoundedRectangle (r, metrics::cellRadius);
                    const int n = step::ratchet (s);
                    const float bw = (r.getWidth() - 8.0f) / (float) n;
                    g.setColour (raised);
                    for (int i = 0; i < n; ++i)
                        g.fillRect (r.getX() + 4.0f + i * bw + 1.0f, r.getY() + 5.0f, std::max (1.5f, bw - 2.0f), r.getHeight() - 10.0f);
                }
                else if (mode == EditMode::Condition)
                {
                    const int c = step::cond (s);
                    g.setColour (c == 0 ? on : text);
                    g.fillRoundedRectangle (r, metrics::cellRadius);
                    g.setColour (raised);
                    g.drawFittedText (c == 0 ? juce::String ("-") : juce::String (step::conditionName (c)), r.toNearestInt(), juce::Justification::centred, 1);
                }
                else // Nudge
                {
                    g.setColour (text.withAlpha (0.25f));
                    g.fillRoundedRectangle (r, metrics::cellRadius);
                    const float n = step::nudge (s) / 100.0f; // -0.5..0.5
                    const float cx = r.getCentreX() + n * r.getWidth();
                    g.setColour (text);
                    g.fillRect (cx - 1.5f, r.getY() + 3.0f, 3.0f, r.getHeight() - 6.0f);
                    g.setColour (textDim);
                    g.fillRect (r.getCentreX() - 0.5f, r.getBottom() - 4.0f, 1.0f, 3.0f);
                }
            }

            if (isPlayhead)
            {
                g.setColour (vel > 0 ? text : accentDim);
                if (vel > 0) g.drawRoundedRectangle (r.reduced (0.5f), metrics::cellRadius, 2.6f);
                else g.fillRoundedRectangle (r, metrics::cellRadius);
            }
        }

        if (row == selected)
        {
            auto first = cellBounds (row, 0);
            g.setColour (accent);
            g.fillRoundedRectangle (0.0f, first.getY(), 3.0f, first.getHeight(), 1.5f);
        }
    }
}

void StepGrid::adjust (int row, int st, int delta)
{
    uint32_t s = get (row, st);
    if (step::vel (s) == 0 && mode != EditMode::Velocity) return;
    switch (mode)
    {
        case EditMode::Velocity:    if (step::vel (s) > 0) s = step::withVel (s, juce::jlimit (1, 127, step::vel (s) + delta * 4)); break;
        case EditMode::Probability: s = step::withProb (s, juce::jlimit (0, 100, step::prob (s) + delta * 5)); break;
        case EditMode::Ratchet:     s = step::withRatchet (s, juce::jlimit (1, 4, step::ratchet (s) + delta)); break;
        case EditMode::Condition:   s = step::withCond (s, (step::cond (s) + delta + step::NumConditions) % step::NumConditions); break;
        case EditMode::Nudge:       s = step::withNudge (s, juce::jlimit (-50, 50, step::nudge (s) + delta * 2)); break;
    }
    set (row, st, s);
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    int row, col;
    drag = Drag::None;
    if (! cellAt (e.position, row, col)) return;
    if (onRowClicked) onRowClicked (row);
    const int st = page * kCols + col;
    if (st >= trackLen (row)) return;

    uint32_t s = get (row, st);
    const bool on = step::vel (s) > 0;
    const bool alt = e.mods.isPopupMenu() || e.mods.isCommandDown();
    dragRow = row; dragStep = st; dragStart = e.position;

    switch (mode)
    {
        case EditMode::Velocity:
            if (alt)
            {
                set (row, st, step::withVel (s, (on && step::vel (s) >= 120) ? step::defaultVelocity : step::accentVelocity));
                return;
            }
            if (! on)
            {
                paintVel = e.mods.isShiftDown() ? step::accentVelocity : step::defaultVelocity;
                set (row, st, step::withVel (s, paintVel));
                drag = Drag::PaintOn;
            }
            else
            {
                drag = Drag::Pending;
                dragStartValue = step::vel (s);
            }
            break;

        case EditMode::Probability:
            if (! on) { set (row, st, step::withVel (s, step::defaultVelocity)); return; }
            drag = Drag::Pending;
            dragStartValue = step::prob (s);
            break;

        case EditMode::Ratchet:
            if (! on) set (row, st, step::withRatchet (step::withVel (s, step::defaultVelocity), 2));
            else      set (row, st, step::withRatchet (s, alt ? (step::ratchet (s) + 2) % 4 + 1 : step::ratchet (s) % 4 + 1));
            break;

        case EditMode::Condition:
            if (! on) s = step::withVel (s, step::defaultVelocity);
            set (row, st, step::withCond (s, (step::cond (s) + (alt ? -1 : 1) + step::NumConditions) % step::NumConditions));
            break;

        case EditMode::Nudge:
            if (! on) { set (row, st, step::withVel (s, step::defaultVelocity)); return; }
            drag = Drag::Value;
            dragStartValue = step::nudge (s);
            break;
    }
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    const auto d = e.position - dragStart;
    int row, col;
    const bool inCell = cellAt (e.position, row, col);
    const int st = page * kCols + col;

    if (drag == Drag::Pending)
    {
        if (std::abs (d.y) > 4.0f) drag = Drag::Value;
        else if (mode == EditMode::Velocity && inCell && (row != dragRow || st != dragStep))
        {
            drag = Drag::PaintOff;
            set (dragRow, dragStep, step::withVel (get (dragRow, dragStep), 0));
        }
    }

    if (drag == Drag::Value)
    {
        const uint32_t s = get (dragRow, dragStep);
        if (mode == EditMode::Velocity)
            set (dragRow, dragStep, step::withVel (s, juce::jlimit (1, 127, dragStartValue - (int) (d.y * 0.8f))));
        else if (mode == EditMode::Probability)
            set (dragRow, dragStep, step::withProb (s, juce::jlimit (0, 100, dragStartValue - (int) (d.y * 0.7f))));
        else if (mode == EditMode::Nudge)
            set (dragRow, dragStep, step::withNudge (s, juce::jlimit (-50, 50, dragStartValue + (int) (d.x * 1.2f))));
        return;
    }

    if ((drag == Drag::PaintOn || drag == Drag::PaintOff) && inCell && st < trackLen (row))
    {
        const uint32_t s = get (row, st);
        if (drag == Drag::PaintOn && step::vel (s) == 0) set (row, st, step::withVel (s, paintVel));
        if (drag == Drag::PaintOff && step::vel (s) > 0) set (row, st, step::withVel (s, 0));
    }
}

void StepGrid::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::Pending && dragRow >= 0)
    {
        const uint32_t s = get (dragRow, dragStep);
        if (mode == EditMode::Velocity)
            set (dragRow, dragStep, step::withVel (s, 0));
        else if (mode == EditMode::Probability)
        {
            const int p = step::prob (s);
            set (dragRow, dragStep, step::withProb (s, p > 75 ? 75 : p > 50 ? 50 : p > 25 ? 25 : 100));
        }
    }
    drag = Drag::None;
}

void StepGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    int row, col;
    if (! cellAt (e.position, row, col)) return;
    const int st = page * kCols + col;
    const uint32_t s = get (row, st);
    if (step::vel (s) == 0) return;
    if (mode == EditMode::Probability) set (row, st, step::withProb (s, 100));
    if (mode == EditMode::Nudge)       set (row, st, step::withNudge (s, 0));
}

void StepGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int row, col;
    if (! cellAt (e.position, row, col)) return;
    const int st = page * kCols + col;
    if (st >= trackLen (row)) return;
    const float dy = w.deltaY != 0.0f ? w.deltaY : -w.deltaX;
    if (std::abs (dy) < 0.01f) return;
    adjust (row, st, dy > 0 ? 1 : -1);
}

void StepGrid::mouseMove (const juce::MouseEvent& e)
{
    int row, col;
    if (! cellAt (e.position, row, col)) { row = col = -1; }
    if (row != hoverRow || col != hoverCol) { hoverRow = row; hoverCol = col; repaint(); }
}

void StepGrid::mouseExit (const juce::MouseEvent&)
{
    hoverRow = hoverCol = -1;
    repaint();
}
} // namespace dl::ui
