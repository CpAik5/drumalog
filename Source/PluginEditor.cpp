#include "PluginEditor.h"

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "1.3.0"   // builds that compile the sources directly (tests)
#endif
#include "Presets.h"

using namespace dl;
using namespace dl::ui;

DrumalogEditor::DrumalogEditor (DrumalogProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    // ---- header -----------------------------------------------------------
    playButton.setClickingTogglesState (false);
    playButton.setTooltip ("Start/stop the internal sequencer (follows the host transport automatically)");
    playButton.onClick = [this] { proc.internalPlay.store (! proc.internalPlay.load()); };
    recButton.getProperties().set ("accentOn", true);
    recButton.setTooltip ("Live record: incoming MIDI notes are written into the pattern while playing");
    recButton.onClick = [this] { proc.recordEnabled.store (! proc.recordEnabled.load()); };
    fillButton.setTooltip ("Hold for FILL: plays steps with the FILL condition");
    fillButton.getProperties().set ("accentOn", true);
    fillButton.onPress = [this] (bool down)
    {
        if (auto* prm = proc.state.getParameter (ids::fill))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (down ? 1.0f : 0.0f);
            prm->endChangeGesture();
        }
    };
    kitBox.addItemList (factoryKitNames(), 1);
    kitBox.setTooltip ("Factory kits: load a complete set of sounds and master settings");
    kitBox.onChange = [this]
    {
        const int idx = kitBox.getSelectedItemIndex();
        if (idx >= 0 && idx != proc.kitIndex.load()) { proc.loadKit (idx); lastKit = idx; }
    };
    menuButton.onClick = [this] { showMainMenu(); };
    for (juce::Component* c : { (juce::Component*) &playButton, (juce::Component*) &recButton, (juce::Component*) &fillButton,
                                (juce::Component*) &kitBox, (juce::Component*) &menuButton, (juce::Component*) &meter })
        content.addAndMakeVisible (c);

    // ---- toolbar ----------------------------------------------------------
    content.addAndMakeVisible (patterns);
    patterns.onChanged = [this] { grid.repaint(); };
    rateBox.addItemList (rateNames(), 1);
    switchBox.addItemList ({ "Beat", "Bar", "Pattern End" }, 1);
    rateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ids::rate, rateBox);
    switchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ids::switchQ, switchBox);
    rateBox.setTooltip ("Step rate");
    switchBox.setTooltip ("When a newly selected pattern starts playing");
    content.addAndMakeVisible (rateBox);
    content.addAndMakeVisible (switchBox);

    const char* modeTips[5] = { "Velocity: click to toggle, drag up/down to set level, right-click for accent",
                                "Probability: drag up/down, click to cycle 75/50/25/100 %",
                                "Ratchet: click to cycle 1-4 hits per step",
                                "Condition: click to cycle FILL / !FILL / 1:2 / 2:2 / 1:4 ...",
                                "Nudge: drag left/right for micro-timing, double-click to reset" };
    for (int i = 0; i < 5; ++i)
    {
        modeButtons[i].setRadioGroupId (11);
        modeButtons[i].setClickingTogglesState (true);
        modeButtons[i].setTooltip (modeTips[i]);
        modeButtons[i].onClick = [this, i] { if (modeButtons[i].getToggleState()) grid.setMode ((EditMode) i); };
        content.addAndMakeVisible (modeButtons[i]);
    }
    modeButtons[0].setToggleState (true, juce::dontSendNotification);

    for (int i = 0; i < 4; ++i)
    {
        pageButtons[i].setRadioGroupId (12);
        pageButtons[i].setClickingTogglesState (true);
        pageButtons[i].onClick = [this, i] { if (pageButtons[i].getToggleState()) setPage (i); };
        content.addAndMakeVisible (pageButtons[i]);
    }
    pageButtons[0].setToggleState (true, juce::dontSendNotification);
    followButton.setClickingTogglesState (true);
    followButton.setToggleState (true, juce::dontSendNotification);
    followButton.setTooltip ("Page follows the playhead");
    content.addAndMakeVisible (followButton);

    // ---- grid ---------------------------------------------------------------
    for (int v = 0; v < kNumVoices; ++v)
    {
        auto h = std::make_unique<TrackHeader> (proc, v);
        h->onSelect = [this] (int voice) { selectVoice (voice); };
        content.addAndMakeVisible (*h);
        headers.push_back (std::move (h));

        auto t = std::make_unique<TrackTail> (proc, v, clipboard);
        t->getPattern = [this] { return editPattern(); };
        t->onChanged = [this] { grid.repaint(); updatePageButtons(); patterns.repaint(); };
        content.addAndMakeVisible (*t);
        tails.push_back (std::move (t));
    }
    grid.onRowClicked = [this] (int v) { selectVoice (v); };
    content.addAndMakeVisible (grid);

    content.addAndMakeVisible (voiceEditor);
    content.addAndMakeVisible (masterPanel);

    selectVoice (0);
    kitBox.setSelectedItemIndex (proc.kitIndex.load(), juce::dontSendNotification);
    lastKit = proc.kitIndex.load();

    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) baseWidth / baseHeight);
        c->setSizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    }
    setSize (baseWidth, baseHeight);
    startTimerHz (30);
}

DrumalogEditor::~DrumalogEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

int DrumalogEditor::editPattern() const
{
    return juce::jlimit (0, kNumPatterns - 1, (int) proc.state.getRawParameterValue (ids::pattern)->load() - 1);
}

void DrumalogEditor::selectVoice (int v)
{
    selectedVoice = v;
    for (int i = 0; i < kNumVoices; ++i) headers[(size_t) i]->setSelected (i == v);
    grid.setSelectedVoice (v);
    voiceEditor.setVoice (v);
}

void DrumalogEditor::setPage (int p)
{
    grid.setPage (p);
    for (int i = 0; i < 4; ++i) pageButtons[i].setToggleState (i == p, juce::dontSendNotification);
    content.repaint (stepNumberArea);
}

void DrumalogEditor::updatePageButtons()
{
    const int maxLen = proc.bank[editPattern()].maxLength();
    const int pages = (maxLen + 15) / 16;
    for (int i = 0; i < 4; ++i) pageButtons[i].setEnabled (i < pages);
    if (grid.getPage() >= pages) setPage (0);
}

void DrumalogEditor::paint (juce::Graphics& g) { g.fillAll (colours::bg); }

void DrumalogEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.setTransform (juce::AffineTransform::scale (scale));
}

void DrumalogEditor::layoutContent()
{
    auto r = content.getLocalBounds().reduced (16, 0);

    // header ------------------------------------------------------------------
    auto header = r.removeFromTop (60).reduced (0, 12);
    logoArea = header.removeFromLeft (200);
    playButton.setBounds (header.removeFromLeft (70));
    header.removeFromLeft (6);
    recButton.setBounds (header.removeFromLeft (52));
    header.removeFromLeft (6);
    fillButton.setBounds (header.removeFromLeft (52));
    header.removeFromLeft (16);
    bpmArea = header.removeFromLeft (120);
    meter.setBounds (header.removeFromRight (14).withSizeKeepingCentre (14, 34));
    header.removeFromRight (12);
    menuButton.setBounds (header.removeFromRight (64));
    header.removeFromRight (6);
    kitBox.setBounds (header.removeFromRight (180));

    // toolbar -----------------------------------------------------------------
    r.removeFromTop (6);
    auto bar = r.removeFromTop (28);
    bar.removeFromLeft (74);
    patterns.setBounds (bar.removeFromLeft (450));
    bar.removeFromLeft (12);
    rateBox.setBounds (bar.removeFromLeft (78));
    bar.removeFromLeft (6);
    switchBox.setBounds (bar.removeFromLeft (110));
    for (int i = 4; i >= 0; --i) { modeButtons[i].setBounds (bar.removeFromRight (i == 4 ? 60 : 54)); bar.removeFromRight (3); }

    // grid ----------------------------------------------------------------------
    r.removeFromTop (10);
    auto numbers = r.removeFromTop (20);
    const int headerW = 112, tailW = 126;
    auto pagesR = numbers.removeFromLeft (headerW);
    followButton.setBounds (numbers.removeFromRight (tailW).reduced (0, 1));
    for (int i = 0; i < 4; ++i) pageButtons[i].setBounds (pagesR.removeFromLeft (22).reduced (1, 1));
    stepNumberArea = numbers.withTrimmedLeft (8).withTrimmedRight (8);

    auto gridArea = r.removeFromTop (kNumVoices * 33);
    auto headersR = gridArea.removeFromLeft (headerW);
    auto tailsR = gridArea.removeFromRight (tailW);
    grid.setBounds (gridArea.reduced (8, 0));
    const int rowH = gridArea.getHeight() / kNumVoices;
    for (int v = 0; v < kNumVoices; ++v)
    {
        headers[(size_t) v]->setBounds (headersR.removeFromTop (rowH));
        tails[(size_t) v]->setBounds (tailsR.removeFromTop (rowH));
    }

    // bottom panels -------------------------------------------------------------
    r.removeFromTop (14);
    auto bottom = r.removeFromTop (r.getHeight() - 14);
    voiceEditor.setBounds (bottom.removeFromLeft (700));
    bottom.removeFromLeft (10);
    masterPanel.setBounds (bottom);
}

void DrumalogEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (colours::bg);

    // logo
    {
        // heavy logotype: bold glyphs with an extra stroke for weight
        const auto logoFont = font (27.0f, true).withExtraKerningFactor (0.02f);
        juce::GlyphArrangement ga;
        ga.addLineOfText (logoFont, "DRUMALOG", (float) logoArea.getX(), (float) logoArea.getY() + 23.0f);
        juce::Path p;
        ga.createPath (p);
        g.setColour (colours::text);
        g.fillPath (p);
        g.strokePath (p, juce::PathStrokeType (0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float logoW = p.getBounds().getRight() - (float) logoArea.getX();
        g.setColour (colours::accent);
        g.fillEllipse ((float) logoArea.getX() + logoW + 5.0f, (float) logoArea.getY() + 4.0f, 8.0f, 8.0f);
        const juce::String version ("v" JucePlugin_VersionString);
        g.setColour (colours::textFaint);
        g.setFont (font (9.0f, true));
        g.drawText (version, juce::Rectangle<float> ((float) logoArea.getX() + logoW + 4.0f, (float) logoArea.getY() + 14.0f, 40.0f, 11.0f),
                    juce::Justification::centredLeft);
        g.setColour (colours::textDim);
        g.setFont (font (9.5f, true));
        // subtitle centred exactly under the logotype
        const auto wordmark = p.getBounds();
        g.drawText ("ANALOG DRUM SYNTHESIZER",
                    juce::Rectangle<float> (wordmark.getX() - 20.0f, (float) logoArea.getY() + 28.0f,
                                            wordmark.getWidth() + 40.0f, 12.0f),
                    juce::Justification::centredTop);
    }

    // tempo readout
    const bool host = proc.hostPlaying.load();
    g.setColour (colours::textDim);
    g.setFont (font (9.5f, true));
    auto b = bpmArea;
    g.drawText (host ? "HOST SYNC" : "TEMPO", b.removeFromTop (12), juce::Justification::centredLeft);
    g.setColour (colours::text);
    g.setFont (font (17.0f, true));
    g.drawText (juce::String (proc.currentBpm.load(), 1) + " BPM", b, juce::Justification::centredLeft);

    // toolbar label
    g.setColour (colours::textDim);
    g.setFont (font (10.0f, true));
    g.drawText ("PATTERN", patterns.getBounds().withX (16).withWidth (70), juce::Justification::centredLeft);

    // step numbers
    if (! stepNumberArea.isEmpty())
    {
        const int page = grid.getPage();
        for (int c = 0; c < 16; ++c)
        {
            // reuse grid geometry: same as StepGrid::cellBounds
            const float w = (float) grid.getWidth();
            const float cellW = (w - 3.0f * 15 - 4.0f * 3) / 16.0f;
            const float x = (float) grid.getX() + c * (cellW + 3.0f) + (c / 4) * 4.0f;
            g.setColour (c % 4 == 0 ? colours::text : colours::textFaint);
            g.setFont (font (10.0f, c % 4 == 0));
            g.drawText (juce::String (page * 16 + c + 1), juce::Rectangle<float> (x, (float) stepNumberArea.getY(), cellW, (float) stepNumberArea.getHeight()),
                        juce::Justification::centred);
        }
    }
}

void DrumalogEditor::timerCallback()
{
    // transport buttons
    const bool host = proc.hostPlaying.load();
    const bool running = host || proc.internalPlay.load();
    playButton.setButtonText (host ? "HOST" : (running ? "STOP" : "PLAY"));
    playButton.setToggleState (running, juce::dontSendNotification);
    recButton.setToggleState (proc.recordEnabled.load(), juce::dontSendNotification);
    fillButton.setToggleState (proc.state.getRawParameterValue (ids::fill)->load() > 0.5f, juce::dontSendNotification);

    const double bpm = proc.currentBpm.load();
    if (std::abs (bpm - lastBpm) > 0.01) { lastBpm = bpm; content.repaint (bpmArea); }

    const int kit = proc.kitIndex.load();
    if (kit != lastKit) { lastKit = kit; kitBox.setSelectedItemIndex (kit, juce::dontSendNotification); }

    const int globalRate = (int) proc.state.getRawParameterValue (ids::rate)->load();
    if (globalRate != lastGlobalRate) { lastGlobalRate = globalRate; for (auto& t : tails) t->repaint(); }

    const int ep = editPattern();
    if (ep != lastEditPattern)
    {
        lastEditPattern = ep;
        grid.setEditPattern (ep);
        updatePageButtons();
        for (auto& t : tails) t->repaint();
    }

    // follow playhead
    if (followButton.getToggleState() && proc.seq.uiRunning.load() && proc.seq.uiPlayingPattern.load() == ep)
    {
        const int st = proc.seq.uiStep[selectedVoice].load();
        if (st >= 0 && st / 16 != grid.getPage() && pageButtons[st / 16].isEnabled()) setPage (st / 16);
    }

    grid.refresh();
    patterns.refresh();
    meter.refresh();
    for (auto& h : headers) h->tick();
}

void DrumalogEditor::showMainMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Save preset...");
    m.addItem (2, "Load preset...");
    m.addSeparator();
    m.addItem (3, "Restore factory patterns");
    m.addItem (4, "Clear all patterns");
    m.addSeparator();
    m.addItem (5, "Reset all sounds (Init kit)");
    m.addSeparator();
    m.addItem (7, "Multi-out: each sound to its own output");
    m.addItem (8, "Multi-out: all sounds to Main");
    m.addSeparator();
    m.addItem (6, "About Drumalog");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton), [this] (int r)
    {
        if (r == 1) savePreset();
        else if (r == 2) loadPreset();
        else if (r == 3) loadFactoryPatterns (proc.bank);
        else if (r == 4) for (int p = 0; p < kNumPatterns; ++p) proc.bank[p].clear();
        else if (r == 5) proc.loadKit (0);
        else if (r == 7) proc.routeAllOutputs (true);
        else if (r == 8) proc.routeAllOutputs (false);
        else if (r == 6)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "Drumalog " + juce::String (JucePlugin_VersionString),
                "Analog-modelled drum synthesizer & step sequencer.\n12 synthesized voices, 16 patterns, "
                "per-step probability / ratchets / conditions / micro-timing,\ndub delay, reverb, glue compression and tape warmth.");
        grid.repaint(); patterns.repaint(); updatePageButtons();
        for (auto& t : tails) t->repaint();
    });
}

void DrumalogEditor::savePreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Save Drumalog preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.drumalog");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                          | juce::FileBrowserComponent::warnAboutOverwriting,
        [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("drumalog");
            if (auto xml = proc.buildPresetTree().createXml())
                xml->writeTo (f);
        });
}

void DrumalogEditor::loadPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Load Drumalog preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.drumalog");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            if (auto xml = juce::XmlDocument::parse (f))
            {
                proc.restoreFromTree (juce::ValueTree::fromXml (*xml));
                grid.repaint(); patterns.repaint(); updatePageButtons();
                for (auto& t : tails) t->repaint();
            }
        });
}
