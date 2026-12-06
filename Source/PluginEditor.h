#pragma once
#include "PluginProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/StepGrid.h"
#include "ui/Panels.h"

class DrumalogEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DrumalogEditor (DrumalogProcessor&);
    ~DrumalogEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 1180;
    static constexpr int baseHeight = 740;

private:
    // Fixed-size canvas that is scaled to the window size.
    class Content : public juce::Component
    {
    public:
        explicit Content (DrumalogEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
        void resized() override { owner.layoutContent(); }
    private:
        DrumalogEditor& owner;
    };

    class MomentaryButton : public juce::TextButton
    {
    public:
        using juce::TextButton::TextButton;
        std::function<void (bool)> onPress;
        void buttonStateChanged() override
        {
            const bool down = isDown();
            if (down != wasDown) { wasDown = down; if (onPress) onPress (down); }
        }
    private:
        bool wasDown = false;
    };

    void paintContent (juce::Graphics&);
    void layoutContent();
    void timerCallback() override;
    void selectVoice (int v);
    int editPattern() const;
    void setPage (int p);
    void updatePageButtons();
    void showMainMenu();
    void savePreset();
    void loadPreset();

    DrumalogProcessor& proc;
    dl::ui::DrumalogLookAndFeel lnf;
    dl::ui::Clipboard clipboard;
    Content content { *this };
    juce::TooltipWindow tooltips { this, 600 };

    // header
    juce::TextButton playButton { "PLAY" }, recButton { "REC" }, menuButton { "MENU" };
    MomentaryButton fillButton { "FILL" };
    juce::ComboBox kitBox;
    dl::ui::Meter meter { proc };
    juce::Rectangle<int> logoArea, bpmArea;

    // sequencer toolbar
    dl::ui::PatternSelector patterns { proc, clipboard };
    juce::ComboBox rateBox, switchBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt, switchAtt;
    juce::TextButton modeButtons[5] { juce::TextButton ("VEL"), juce::TextButton ("PROB"), juce::TextButton ("RATCH"),
                                      juce::TextButton ("COND"), juce::TextButton ("NUDGE") };
    juce::TextButton pageButtons[4] { juce::TextButton ("1"), juce::TextButton ("2"), juce::TextButton ("3"), juce::TextButton ("4") };
    juce::TextButton followButton { "FOLLOW" };

    // grid
    std::vector<std::unique_ptr<dl::ui::TrackHeader>> headers;
    std::vector<std::unique_ptr<dl::ui::TrackTail>> tails;
    dl::ui::StepGrid grid { proc };
    juce::Rectangle<int> stepNumberArea;

    // bottom
    dl::ui::VoiceEditor voiceEditor { proc };
    dl::ui::MasterPanel masterPanel { proc };

    int selectedVoice = 0;
    int lastEditPattern = -1;
    int lastKit = -1;
    int lastGlobalRate = -1;
    double lastBpm = 0.0;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumalogEditor)
};
