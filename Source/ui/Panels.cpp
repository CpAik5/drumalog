#include "Panels.h"
#include "../Presets.h"

namespace dl::ui
{
using namespace colours;

// ============================================================================
Knob::Knob()
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (180);
    slider.setVelocityBasedMode (false);
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void Knob::attach (APVTS& s, const juce::String& id, const juce::String& l, bool bipolar)
{
    attachment.reset();
    param = s.getParameter (id);
    label = l;
    slider.getProperties().set ("bipolar", bipolar);
    if (param != nullptr)
    {
        attachment = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        slider.setTooltip (param->getName (64));
    }
    repaint();
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (16);
    const int s = std::min (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::paint (juce::Graphics& g)
{
    const bool hot = slider.isMouseOverOrDragging();
    auto r = getLocalBounds().removeFromBottom (16);
    g.setFont (font (10.5f, hot));
    g.setColour (hot ? text : textDim);
    const juce::String t = (hot && param != nullptr) ? param->getCurrentValueAsText() : label.toUpperCase();
    g.drawFittedText (t, r, juce::Justification::centred, 1);
}

// ============================================================================
void DragBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (metrics::lineW * 0.5f);
    g.setColour (raised);
    g.fillRoundedRectangle (r, metrics::radius);
    g.setColour (isMouseOver() ? textDim : line);
    g.drawRoundedRectangle (r, metrics::radius, metrics::lineW);
    const juce::String t = getText ? getText() : juce::String();   // may update `dim`
    g.setColour (dim ? textFaint : text);
    g.setFont (font (std::min (13.0f, getHeight() * 0.55f), true));
    g.drawFittedText (t, getLocalBounds().reduced (2, 0), juce::Justification::centred, 1);
}

void DragBox::mouseDown (const juce::MouseEvent& e) { lastY = e.position.y; moved = false; }

void DragBox::mouseDrag (const juce::MouseEvent& e)
{
    const float dy = lastY - e.position.y;
    if (std::abs (dy) >= 5.0f)
    {
        const int steps = (int) (dy / 5.0f);
        lastY -= steps * 5.0f;
        moved = true;
        if (onStep) onStep (steps * (e.mods.isShiftDown() ? 10 : 1));
        repaint();
    }
}

void DragBox::mouseUp (const juce::MouseEvent&)
{
    if (! moved && onClick) onClick();
    repaint();
}

// ============================================================================
TrackHeader::TrackHeader (DrumalogProcessor& p, int v) : proc (p), voice (v)
{
    for (auto* b : { &mute, &solo })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    solo.getProperties().set ("accentOn", true);
    mute.setTooltip ("Mute");
    solo.setTooltip ("Solo");
    muteAtt = std::make_unique<APVTS::ButtonAttachment> (proc.state, vpid (voice, ids::mute), mute);
    soloAtt = std::make_unique<APVTS::ButtonAttachment> (proc.state, vpid (voice, ids::solo), solo);
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().reduced (0, 2);
    solo.setBounds (r.removeFromRight (22));
    r.removeFromRight (3);
    mute.setBounds (r.removeFromRight (22));
}

void TrackHeader::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (0, 2).toFloat();
    r.removeFromRight (50.0f);
    auto nameR = r.reduced (0.0f, 0.0f);
    g.setColour (selected ? raised : panel);
    g.fillRoundedRectangle (nameR, metrics::radius);
    if (selected)
    {
        g.setColour (text.withAlpha (0.9f));
        g.drawRoundedRectangle (nameR.reduced (1.0f), metrics::radius, 2.0f);
    }
    // hit LED
    const auto led = juce::Rectangle<float> (nameR.getX() + 7.0f, nameR.getCentreY() - 3.0f, 6.0f, 6.0f);
    g.setColour (line);
    g.fillEllipse (led);
    if (flash > 0.01f)
    {
        g.setColour (accent.withAlpha (flash));
        g.fillEllipse (led);
    }
    g.setColour (selected ? text : text.withAlpha (0.8f));
    g.setFont (font (11.5f, true));
    g.drawText (voiceInfo (voice).shortName, nameR.withTrimmedLeft (20.0f), juce::Justification::centredLeft);
}

void TrackHeader::mouseDown (const juce::MouseEvent&)
{
    proc.previewVoice (voice);
    if (onSelect) onSelect (voice);
}

void TrackHeader::tick()
{
    const int h = proc.hitCount[voice].load();
    if (h != lastHits) { lastHits = h; flash = 1.0f; repaint(); }
    else if (flash > 0.0f) { flash = std::max (0.0f, flash - 0.12f); repaint(); }
}

// ============================================================================
TrackTail::TrackTail (DrumalogProcessor& p, int v, Clipboard& c) : proc (p), voice (v), clip (c)
{
    length.getText = [this] { return juce::String (proc.bank.length (getPattern ? getPattern() : 0, voice)); };
    length.onStep = [this] (int d)
    {
        const int pat = getPattern ? getPattern() : 0;
        proc.bank.setLength (pat, voice, proc.bank.length (pat, voice) + d);
        if (onChanged) onChanged();
    };
    length.onClick = [this] { showMenu(); };
    length.setTooltip ("Track length: drag to change, click for the track menu");
    addAndMakeVisible (length);
    menu.onClick = [this] { showMenu(); };
    menu.setTooltip ("Track tools: Euclidean, randomise, shift, copy/paste...");
    addAndMakeVisible (menu);

    rate.getText = [this]
    {
        const int r = proc.bank.rate (getPattern ? getPattern() : 0, voice);
        rate.dim = r == 0;   // following the global step rate
        return r == 0 ? rateNames()[(int) proc.state.getRawParameterValue (ids::rate)->load()].removeCharacters (" ")
                      : juce::String (trackrate::name (r)).removeCharacters (" ");
    };
    rate.onStep = [this] (int d)
    {
        const int pat = getPattern ? getPattern() : 0;
        proc.bank.setRate (pat, voice, proc.bank.rate (pat, voice) + (d > 0 ? 1 : -1));
        if (onChanged) onChanged();
    };
    rate.onClick = [this] { showRateMenu(); };
    rate.onDoubleClick = [this]
    {
        proc.bank.setRate (getPattern ? getPattern() : 0, voice, 0);
        if (onChanged) onChanged();
    };
    rate.setTooltip ("Track rate: click to choose, drag to change. Grey = follows the global step rate.");
    addAndMakeVisible (rate);
}

void TrackTail::showRateMenu()
{
    const int pat = getPattern ? getPattern() : 0;
    const int cur = proc.bank.rate (pat, voice);
    juce::PopupMenu m;
    m.addSectionHeader (juce::String (voiceInfo (voice).name).toUpperCase() + " RATE");
    m.addItem (1, "Global (" + rateNames()[(int) proc.state.getRawParameterValue (ids::rate)->load()] + ")", true, cur == 0);
    m.addSeparator();
    for (int r = 1; r < trackrate::kNum; ++r) m.addItem (1 + r, trackrate::name (r), true, cur == r);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rate), [this, pat] (int res)
    {
        if (res <= 0) return;
        proc.bank.setRate (pat, voice, res - 1);
        if (onChanged) onChanged();
    });
}

void TrackTail::resized()
{
    auto r = getLocalBounds().reduced (0, 2);
    menu.setBounds (r.removeFromRight (26));
    r.removeFromRight (4);
    length.setBounds (r.removeFromRight (34));
    r.removeFromRight (4);
    rate.setBounds (r);
}

void TrackTail::showMenu()
{
    const int pat = getPattern ? getPattern() : 0;
    const int len = proc.bank.length (pat, voice);
    juce::PopupMenu m, every, euc, rnd, lens;
    for (int n : { 1, 2, 3, 4, 8 }) every.addItem (100 + n, "Every " + juce::String (n) + (n == 1 ? " step" : " steps"));
    for (int h = 1; h <= std::min (len, 16); ++h) euc.addItem (200 + h, juce::String (h) + " hits / " + juce::String (len));
    rnd.addItem (301, "Sparse"); rnd.addItem (302, "Medium"); rnd.addItem (303, "Dense");
    for (int l : { 3, 4, 5, 6, 7, 8, 12, 16, 24, 32, 48, 64 }) lens.addItem (400 + l, juce::String (l) + " steps", true, l == len);

    m.addSectionHeader (juce::String (voiceInfo (voice).name).toUpperCase());
    m.addItem (1, "Clear");
    m.addSubMenu ("Fill", every);
    m.addSubMenu ("Euclidean", euc);
    m.addSubMenu ("Randomise", rnd);
    m.addSeparator();
    m.addItem (2, "Shift left");
    m.addItem (3, "Shift right");
    m.addItem (4, "Reverse");
    m.addItem (5, "Double length (copy)", len * 2 <= kMaxSteps);
    m.addSeparator();
    m.addItem (6, "Copy track");
    m.addItem (7, "Paste track", clip.hasTrack);
    m.addSeparator();
    m.addSubMenu ("Length", lens);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menu), [this, pat, len] (int r)
    {
        auto& bank = proc.bank;
        if (r == 1) for (int i = 0; i < kMaxSteps; ++i) bank.set (pat, voice, i, step::empty);
        else if (r == 2) shiftTrack (bank, pat, voice, -1);
        else if (r == 3) shiftTrack (bank, pat, voice, 1);
        else if (r == 4)
        {
            for (int i = 0; i < len / 2; ++i)
            {
                const uint32_t a = bank.get (pat, voice, i), b = bank.get (pat, voice, len - 1 - i);
                bank.set (pat, voice, i, b); bank.set (pat, voice, len - 1 - i, a);
            }
        }
        else if (r == 5)
        {
            for (int i = 0; i < len; ++i) bank.set (pat, voice, len + i, bank.get (pat, voice, i));
            bank.setLength (pat, voice, len * 2);
        }
        else if (r == 6)
        {
            clip.hasTrack = true; clip.trackLength = len; clip.trackRate = bank.rate (pat, voice);
            for (int i = 0; i < kMaxSteps; ++i) clip.track[(size_t) i] = bank.get (pat, voice, i);
        }
        else if (r == 7 && clip.hasTrack)
        {
            bank.setLength (pat, voice, clip.trackLength);
            bank.setRate (pat, voice, clip.trackRate);
            for (int i = 0; i < kMaxSteps; ++i) bank.set (pat, voice, i, clip.track[(size_t) i]);
        }
        else if (r > 100 && r < 200)
        {
            const int n = r - 100;
            for (int i = 0; i < kMaxSteps; ++i)
                bank.set (pat, voice, i, (i < len && i % n == 0) ? step::make (step::defaultVelocity) : step::empty);
        }
        else if (r > 200 && r < 300) euclid (bank, pat, voice, r - 200, len, 0);
        else if (r > 300 && r < 400) randomiseTrack (bank, pat, voice, (r - 300) * 0.2f, rng);
        else if (r > 400) bank.setLength (pat, voice, r - 400);
        if (r != 0 && onChanged) onChanged();
    });
}

// ============================================================================
VoiceEditor::VoiceEditor (DrumalogProcessor& p) : proc (p)
{
    for (auto& k : knobs) addAndMakeVisible (k);
    for (auto* c : { &model, &choke, &output }) addAndMakeVisible (*c);
    model.setTooltip ("Synthesis model");
    choke.setTooltip ("Choke group: voices in the same group cut each other off");
    output.setTooltip ("Output bus (enable aux outputs in your DAW)");
    setVoice (0);
}

void VoiceEditor::setVoice (int v)
{
    if (v == voice) return;
    voice = v;
    const auto& info = voiceInfo (v);
    auto& s = proc.state;
    knobs[0].attach (s, vpid (v, ids::tune),  "Tune", true);
    knobs[1].attach (s, vpid (v, ids::decay), "Decay");
    knobs[2].attach (s, vpid (v, ids::tone),  info.toneLabel);
    knobs[3].attach (s, vpid (v, ids::snap),  info.snapLabel);
    knobs[4].attach (s, vpid (v, ids::a),     info.aLabel);
    knobs[5].attach (s, vpid (v, ids::b),     info.bLabel);
    knobs[6].attach (s, vpid (v, ids::drive), "Drive");
    knobs[7].attach (s, vpid (v, ids::level), "Level");
    knobs[8].attach (s, vpid (v, ids::pan),   "Pan", true);
    knobs[9].attach (s, vpid (v, ids::sendD), "Delay");
    knobs[10].attach (s, vpid (v, ids::sendR), "Reverb");

    auto bindCombo = [&] (juce::ComboBox& box, std::unique_ptr<APVTS::ComboBoxAttachment>& att, const char* id)
    {
        att.reset();
        box.clear (juce::dontSendNotification);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (vpid (v, id))))
            box.addItemList (c->choices, 1);
        att = std::make_unique<APVTS::ComboBoxAttachment> (s, vpid (v, id), box);
    };
    bindCombo (model, modelAtt, ids::model);
    bindCombo (choke, chokeAtt, ids::choke);
    bindCombo (output, outAtt, ids::out);
    repaint();
}

void VoiceEditor::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto top = r.removeFromTop (28);
    titleArea = top.removeFromLeft (170);
    top.removeFromLeft (8);
    model.setBounds (top.removeFromLeft (120));
    output.setBounds (top.removeFromRight (124));
    top.removeFromRight (40);
    choke.setBounds (top.removeFromRight (62));

    r.removeFromTop (14);
    const int n = (int) knobs.size();
    const int sep = 18;
    const int kw = (r.getWidth() - sep) / n;
    const int rowH = std::min (r.getHeight(), kw + 22);
    r.removeFromTop ((r.getHeight() - rowH) / 2);
    auto row = r.removeFromTop (rowH);
    for (int i = 0; i < n; ++i)
    {
        if (i == 7) row.removeFromLeft (sep);
        knobs[(size_t) i].setBounds (row.removeFromLeft (kw));
    }
}

void VoiceEditor::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), metrics::panelRadius);
    g.setColour (text);
    g.setFont (font (20.0f, true));
    g.drawText (juce::String (voiceInfo (voice).name).toUpperCase(), titleArea, juce::Justification::centredLeft);

    g.setColour (textDim);
    g.setFont (font (10.0f, true));
    g.drawText ("CHOKE", choke.getBounds().translated (-44, 0).withWidth (40), juce::Justification::centredRight);
    g.drawText ("OUT", output.getBounds().translated (-34, 0).withWidth (30), juce::Justification::centredRight);

    // divider between sound and mix knobs
    const auto k7 = knobs[7].getBounds();
    g.setColour (line);
    g.fillRect (k7.getX() - 9, k7.getY() + 8, 1, k7.getHeight() - 16);
}

void VoiceEditor::mouseDown (const juce::MouseEvent& e)
{
    if (titleArea.contains (e.getPosition())) proc.previewVoice (voice);
}

// ============================================================================
MasterPanel::MasterPanel (DrumalogProcessor& p) : proc (p)
{
    auto& s = proc.state;
    groove[0].attach (s, ids::swing, "Swing");
    groove[1].attach (s, ids::humanize, "Humanize");
    groove[2].attach (s, ids::dynamics, "Dynamics");
    groove[3].attach (s, ids::analog, "Analog");
    groove[4].attach (s, ids::tempo, "Tempo");
    bus[0].attach (s, ids::duck, "Kick Duck");
    bus[1].attach (s, ids::mdrive, "Tape");
    bus[2].attach (s, ids::low, "Low End");
    bus[3].attach (s, ids::comp, "Glue");
    bus[4].attach (s, ids::filter, "Filter", true);
    bus[5].attach (s, ids::filterRes, "Reso");
    bus[6].attach (s, ids::volume, "Volume");
    fx[0].attach (s, ids::dlyTime, "Time");
    fx[1].attach (s, ids::dlyFb, "Feedback");
    fx[2].attach (s, ids::dlyTone, "Tone");
    fx[3].attach (s, ids::dlyReturn, "Delay");
    fx[4].attach (s, ids::revSize, "Size");
    fx[5].attach (s, ids::revDamp, "Damp");
    fx[6].attach (s, ids::revReturn, "Reverb");
    groove[4].slider.setTooltip ("Internal tempo (used when the host transport is stopped)");

    for (auto& k : groove) addChildComponent (k);
    for (auto& k : bus) addChildComponent (k);
    for (auto& k : fx) addChildComponent (k);
    ping.setClickingTogglesState (true);
    addChildComponent (ping);
    pingAtt = std::make_unique<APVTS::ButtonAttachment> (s, ids::dlyPing, ping);

    for (int i = 0; i < 3; ++i)
    {
        tabs[i].setRadioGroupId (77);
        tabs[i].setClickingTogglesState (true);
        tabs[i].onClick = [this, i] { showPage (i); };
        addAndMakeVisible (tabs[i]);
    }
    tabs[1].setToggleState (true, juce::dontSendNotification);
    showPage (1);
}

void MasterPanel::showPage (int p)
{
    page = p;
    for (auto& k : groove) k.setVisible (p == 0);
    for (auto& k : bus) k.setVisible (p == 1);
    for (auto& k : fx) k.setVisible (p == 2);
    ping.setVisible (p == 2);
    repaint();
}

void MasterPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto top = r.removeFromTop (28);
    top.removeFromLeft (80);
    for (auto& t : tabs) { t.setBounds (top.removeFromLeft (64)); top.removeFromLeft (4); }
    ping.setBounds (top.removeFromRight (84).reduced (0, 2));
    r.removeFromTop (14);

    auto layoutRow = [&] (auto& arr, int slots)
    {
        const int kw = r.getWidth() / slots;
        const int rowH = std::min (r.getHeight(), kw + 22);
        auto row = r.withHeight (rowH).withY (r.getY() + (r.getHeight() - rowH) / 2);
        for (auto& k : arr) k.setBounds (row.removeFromLeft (kw));
    };
    layoutRow (groove, 7);
    layoutRow (bus, 7);
    layoutRow (fx, 7);
}

void MasterPanel::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), metrics::panelRadius);
    g.setColour (text);
    g.setFont (font (20.0f, true));
    g.drawText ("MASTER", getLocalBounds().reduced (16, 12).removeFromTop (28), juce::Justification::centredLeft);
    if (page == 2)
    {
        const auto a = fx[4].getBounds();
        g.setColour (line);
        g.fillRect (a.getX(), a.getY() + 8, 1, a.getHeight() - 16);
    }
}

// ============================================================================
PatternSelector::PatternSelector (DrumalogProcessor& p, Clipboard& c) : proc (p), clip (c)
{
    setTooltip ("Click: select pattern (switches at the next bar while playing)  |  Right-click: copy / paste / clear / factory");
}

juce::Rectangle<float> PatternSelector::slot (int i) const
{
    const float gap = 4.0f;
    const float w = ((float) getWidth() - gap * 15.0f - 6.0f * 3.0f) / 16.0f;
    return { i * (w + gap) + (i / 4) * 6.0f, 0.0f, w, (float) getHeight() };
}

bool PatternSelector::hasContent (int p) const
{
    for (int v = 0; v < kNumVoices; ++v)
        for (int s = 0; s < proc.bank.length (p, v); ++s)
            if (step::vel (proc.bank.get (p, v, s)) > 0) return true;
    return false;
}

void PatternSelector::refresh()
{
    const int playing = proc.seq.uiRunning.load() ? proc.seq.uiPlayingPattern.load() : -1;
    const int requested = (int) proc.state.getRawParameterValue (ids::pattern)->load() - 1;
    const bool queued = playing >= 0 && playing != requested;
    if (++blinkCounter >= 8) { blinkCounter = 0; blink = ! blink; if (queued) repaint(); }
    if (playing != lastPlaying || requested != lastRequested) { lastPlaying = playing; lastRequested = requested; repaint(); }
}

void PatternSelector::paint (juce::Graphics& g)
{
    const int requested = (int) proc.state.getRawParameterValue (ids::pattern)->load() - 1;
    const int playing = proc.seq.uiRunning.load() ? proc.seq.uiPlayingPattern.load() : -1;
    g.setFont (font (11.0f, true));
    for (int i = 0; i < kNumPatterns; ++i)
    {
        auto r = slot (i).reduced (0.5f);
        const bool sel = i == requested;
        const bool queued = sel && playing >= 0 && playing != requested;
        juce::Colour fill = raised, txt = hasContent (i) ? text.withAlpha (0.75f) : textFaint;
        if (sel && ! queued) { fill = accent; txt = raised; }
        if (queued) { fill = blink ? accent : accentDim; txt = text; }
        g.setColour (fill);
        g.fillRoundedRectangle (r, metrics::radius);
        if (i == playing && ! sel)
        {
            g.setColour (text);
            g.drawRoundedRectangle (r.reduced (1.0f), metrics::radius, 2.0f);
        }
        g.setColour (txt);
        g.drawText (juce::String (i + 1), r, juce::Justification::centred);
    }
}

void PatternSelector::mouseDown (const juce::MouseEvent& e)
{
    int idx = -1;
    for (int i = 0; i < kNumPatterns; ++i)
        if (slot (i).contains (e.position)) idx = i;
    if (idx < 0) return;

    auto select = [this] (int i)
    {
        if (auto* p = proc.state.getParameter (ids::pattern))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) (i + 1)));
        if (onChanged) onChanged();
        repaint();
    };

    if (! e.mods.isPopupMenu()) { select (idx); return; }

    juce::PopupMenu m, factory;
    const auto names = factoryPatternNames();
    for (int i = 0; i < names.size(); ++i) factory.addItem (100 + i, names[i]);
    m.addSectionHeader ("PATTERN " + juce::String (idx + 1));
    m.addItem (1, "Copy");
    m.addItem (2, "Paste", clip.hasPattern);
    m.addItem (3, "Clear");
    m.addSubMenu ("Load factory groove", factory);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, idx, select] (int r)
    {
        auto& bank = proc.bank;
        if (r == 1)
        {
            clip.hasPattern = true;
            for (int v = 0; v < kNumVoices; ++v)
            {
                clip.patternLengths[(size_t) v] = bank.length (idx, v);
                clip.patternRates[(size_t) v] = bank.rate (idx, v);
                for (int s = 0; s < kMaxSteps; ++s) clip.pattern[(size_t) v][(size_t) s] = bank.get (idx, v, s);
            }
        }
        else if (r == 2 && clip.hasPattern)
        {
            for (int v = 0; v < kNumVoices; ++v)
            {
                bank.setLength (idx, v, clip.patternLengths[(size_t) v]);
                bank.setRate (idx, v, clip.patternRates[(size_t) v]);
                for (int s = 0; s < kMaxSteps; ++s) bank.set (idx, v, s, clip.pattern[(size_t) v][(size_t) s]);
            }
        }
        else if (r == 3) bank[idx].clear();
        else if (r >= 100)
        {
            auto tmp = std::make_unique<PatternBank>();
            loadFactoryPatterns (*tmp);
            for (int v = 0; v < kNumVoices; ++v)
            {
                bank.setLength (idx, v, tmp->length (r - 100, v));
                bank.setRate (idx, v, tmp->rate (r - 100, v));
                for (int s = 0; s < kMaxSteps; ++s) bank.set (idx, v, s, tmp->get (r - 100, v, s));
            }
        }
        if (r != 0) select (idx);
    });
}

// ============================================================================
void Meter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto toNorm = [] (float lin)
    {
        const float db = juce::Decibels::gainToDecibels (lin, -60.0f);
        return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    };
    const float lv[2] = { toNorm (proc.meterL.load()), toNorm (proc.meterR.load()) };
    const float bw = (r.getWidth() - 3.0f) * 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        auto bar = juce::Rectangle<float> (r.getX() + c * (bw + 3.0f), r.getY(), bw, r.getHeight());
        g.setColour (raised);
        g.fillRoundedRectangle (bar, 3.0f);
        auto fillR = bar.withTop (bar.getBottom() - bar.getHeight() * lv[c]);
        g.setColour (lv[c] > 0.985f ? accent.darker (0.5f) : accent);
        g.fillRoundedRectangle (fillR, 3.0f);
    }
}
} // namespace dl::ui
