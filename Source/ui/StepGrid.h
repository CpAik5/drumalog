#pragma once
#include "LookAndFeel.h"
#include "../PluginProcessor.h"

namespace dl::ui
{
enum class EditMode { Velocity, Probability, Ratchet, Condition, Nudge };

// Draws and edits the 12 x 16 visible steps of one pattern page.
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (DrumalogProcessor&);

    void setEditPattern (int p)   { if (p != pattern) { pattern = p; repaint(); } }
    void setPage (int p)          { if (p != page) { page = p; repaint(); } }
    void setMode (EditMode m)     { mode = m; repaint(); }
    void setSelectedVoice (int v) { if (v != selected) { selected = v; repaint(); } }
    int getPage() const noexcept  { return page; }

    void refresh(); // called from the editor timer

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    std::function<void (int voice)> onRowClicked;

private:
    juce::Rectangle<float> cellBounds (int row, int col) const;
    bool cellAt (juce::Point<float> p, int& row, int& col) const;
    uint32_t get (int row, int st) const { return proc.bank.get (pattern, row, st); }
    void set (int row, int st, uint32_t v) { proc.bank.set (pattern, row, st, v); repaint(); }
    int trackLen (int row) const { return proc.bank.length (pattern, row); }
    void adjust (int row, int st, int delta);

    DrumalogProcessor& proc;
    int pattern = 0, page = 0, selected = 0;
    EditMode mode = EditMode::Velocity;

    enum class Drag { None, Pending, PaintOn, PaintOff, Value };
    Drag drag = Drag::None;
    int dragRow = -1, dragStep = -1, dragStartValue = 0, paintVel = 100;
    juce::Point<float> dragStart;
    int hoverRow = -1, hoverCol = -1;

    std::array<int, kNumVoices> lastStep {};
    bool lastRunning = false;
    int lastPlayingPattern = -1;
};
} // namespace dl::ui
