// OfficinaFX Rig Chain - editor. GPLv3.
#include "RigChainEditor.h"

namespace ofx::rigchain
{
using namespace gui;
using namespace gui::theme;

namespace
{
const juce::Colour kAccent { 0xffc9a25e };
constexpr int kPreY = 70, kLoopY = 482, kBoxX = 18, kBoxStep = 120;
constexpr int kViewW = 8 * kBoxStep - 8, kScrollBar = 5; // eight boxes fill the panel exactly at the base width

void setFileState (gui::FilePicker& picker, const juce::File& file, rig::SlotStatus status)
{
    if (picker.getFile() != file)
        picker.setFile (file);
    picker.setProblem (status == rig::SlotStatus::Missing ? FilePicker::Problem::Missing
                       : status == rig::SlotStatus::Invalid ? FilePicker::Problem::Invalid : FilePicker::Problem::None);
}
} // namespace

void RigChainEditor::Flow::paint (juce::Graphics& g)
{
    // before the amp -> (down, back) -> amp -> (down, back) -> send / return -> cabinet
    juce::Path p;
    const float pre = kPreY + 100.0f, loop = kLoopY + 100.0f, amp = 362.0f;
    const float extra = (float) (getWidth() - kBaseWidth), right = 976.0f + extra;
    p.startNewSubPath (4.0f, pre);
    p.lineTo (right, pre);
    p.lineTo (right, 284.0f);
    p.lineTo (4.0f, 284.0f);
    p.lineTo (4.0f, amp);
    p.lineTo (46.0f, amp); // the amp row: only between its controls, not across them
    for (auto [from, to] : { std::pair { 104.0f, 136.0f }, std::pair { 498.0f + extra, 524.0f + extra }, std::pair { 952.0f + extra, right } })
    {
        p.startNewSubPath (from, amp);
        p.lineTo (to, amp);
    }
    p.lineTo (right, 440.0f);
    p.lineTo (4.0f, 440.0f);
    p.lineTo (4.0f, loop);
    p.lineTo (990.0f + extra, loop);
    g.setColour (kAccent.withAlpha (0.75f));
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    for (auto at : { juce::Point<float> (500.0f + extra * 0.5f, 284.0f), juce::Point<float> (500.0f + extra * 0.5f, 440.0f) })
    {
        juce::Path head; // pointing left: the way back to the start of the next row
        head.addTriangle (at.x - 7.0f, at.y, at.x + 3.0f, at.y - 5.0f, at.x + 3.0f, at.y + 5.0f);
        g.fillPath (head);
    }
}

RigChainEditor::PowerButton::PowerButton (juce::AudioProcessorValueTreeState& state, const juce::String& paramId)
    : juce::Button (paramId), attachment (state, paramId, *this)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void RigChainEditor::PowerButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (down ? 4.0f : 3.0f);
    const bool on = getToggleState();
    g.setColour (panel.brighter (highlighted ? 0.12f : 0.04f));
    g.fillEllipse (r);
    g.setColour (on ? kAccent : border.brighter (0.2f));
    g.drawEllipse (r.reduced (1.0f), 2.0f);
    // the usual power symbol: an open circle with a bar at the top
    const auto c = r.getCentre();
    const float radius = r.getWidth() * 0.22f;
    juce::Path symbol;
    symbol.addCentredArc (c.x, c.y, radius, radius, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
    symbol.startNewSubPath (c.x, c.y - radius * 1.25f);
    symbol.lineTo (c.x, c.y - radius * 0.1f);
    g.setColour (on ? kAccent : textDim);
    g.strokePath (symbol, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

RigChainEditor::Notice::Notice()
{
    setWantsKeyboardFocus (true);
    ok.setColour (juce::TextButton::buttonColourId, copper);
    ok.setColour (juce::TextButton::textColourOffId, background);
    ok.onClick = [this] { setVisible (false); };
    addAndMakeVisible (ok);
}

void RigChainEditor::Notice::show (const juce::String& newText)
{
    message = newText;
    ok.setButtonText (tr ("button.ok"));
    setVisible (true);
    toFront (false);
    if (isShowing())
        grabKeyboardFocus();
    repaint();
}

void RigChainEditor::Notice::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    const auto area = panelArea();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (area.toFloat(), 8.0f);
    g.setColour (kAccent);
    g.drawRoundedRectangle (area.toFloat(), 8.0f, 1.2f);
    g.setColour (text);
    g.setFont (juce::Font (15.0f));
    g.drawFittedText (message, area.reduced (20, 14).withTrimmedBottom (40), juce::Justification::centred, 4, 1.0f);
}

void RigChainEditor::Notice::resized()
{
    const auto area = panelArea();
    ok.setBounds (area.getCentreX() - 45, area.getBottom() - 42, 90, 28);
}

void RigChainEditor::Notice::mouseUp (const juce::MouseEvent& e)
{
    if (! panelArea().contains (e.getPosition()))
        setVisible (false);
}

bool RigChainEditor::Notice::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey && key != juce::KeyPress::returnKey)
        return false;
    setVisible (false);
    return true;
}

RigChainEditor::RigChainEditor (RigChainProcessor& p)
    : OfxEditorBase (p, kBaseWidth, 720, kMaxWidth),
      proc (p),
      header (p.getState(), p.getPresets(), "Rig Chain", kAccent),
      prePanel ("rig.panel.pre", kAccent),
      ampPanel ("rig.panel.amp", kAccent),
      loopPanel ("rig.panel.loop", kAccent),
      cabPanel ("rig.panel.cab", kAccent),
      ampPower (p.getState(), ids::ampOn),
      cabPicker (kAccent, "rig.loadCab"),
      ampPicker (kAccent),
      ampEq (p.getState(), ids::ampEqOn, "rig.amp.eq", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "rig.in"),
      outMeter (OfxMeter::Kind::Level, 2, "rig.out")
{
    content.addAndMakeVisible (header);
    for (auto* c : { &prePanel, &ampPanel, &loopPanel, &cabPanel })
        content.addAndMakeVisible (*c);
    content.addAndMakeVisible (flow);

    for (int s = 0; s < 2; ++s)
    {
        auto& row = rows[(size_t) s];
        row.strip.setInterceptsMouseClicks (false, true);
        row.view.setViewedComponent (&row.strip, false);
        row.view.setScrollBarsShown (false, true);
        row.view.setScrollBarThickness (kScrollBar);
        content.addAndMakeVisible (row.view);
        row.caption.setFont (juce::Font (11.0f, juce::Font::bold));
        row.caption.setColour (juce::Label::textColourId, textDim);
        row.caption.setJustificationType (juce::Justification::centredRight);
        content.addAndMakeVisible (row.caption);
        content.addAndMakeVisible (row.places);
        row.places.onClick = [this, s] { showPlacesMenu (s); };
    }
    for (int i = 0; i < kPositions; ++i)
    {
        boxes.push_back (std::make_unique<PedalBox> (proc, i, [this] { refresh(); }));
        rows[(size_t) (i / kPlaces)].strip.addChildComponent (*boxes.back());
        boxes.back()->onInserted = [this] (int position) { reveal (position); };
        boxes.back()->onNoRoom = [this] { showNotice (tr ("rig.noRoom")); };
    }

    content.addAndMakeVisible (ampPower);
    ampPower.setBounds (47, 334, 56, 56);
    ampPower.setTooltip (tr ("rig.amp.on"));
    content.addAndMakeVisible (ampPicker);
    ampPicker.setExtensions ({ "nam" });
    ampPicker.setClearable (true);
    ampPicker.onFileChosen = [this] (const juce::File& f) { proc.setAmpFile (f); refresh(); };
    ampPicker.onFileCleared = [this] { proc.setAmpFile ({}); refresh(); };
    const char* knobIds[5] = { ids::ampGain, ids::ampBass, ids::ampMid, ids::ampTreble, ids::ampLevel };
    const char* keys[5] = { "rig.amp.gain", "rig.amp.bass", "rig.amp.mid", "rig.amp.treble", "rig.amp.level" };
    for (int i = 0; i < 5; ++i)
    {
        ampKnobs.push_back (std::make_unique<OfxKnob> (p.getState(), knobIds[i], keys[i], kAccent));
        content.addAndMakeVisible (*ampKnobs.back());
    }

    content.addAndMakeVisible (ampEq);
    content.addChildComponent (notice);

    content.addAndMakeVisible (inMeter);
    content.addAndMakeVisible (outMeter);

    content.addAndMakeVisible (cabPicker);
    cabPicker.setExtensions ({ "wav", "aif", "aiff", "flac", "ogg", "nam" });
    cabPicker.setClearable (true);
    cabPicker.onFileChosen = [this] (const juce::File& f) { proc.setCabFile (f); refresh(); };
    cabPicker.onFileCleared = [this] { proc.setCabFile ({}); refresh(); };
    content.addAndMakeVisible (cabHint);
    cabHint.setFont (juce::Font (11.0f));
    cabHint.setColour (juce::Label::textColourId, textDim);
    cabHint.setJustificationType (juce::Justification::centredTop);
    cabHint.setMinimumHorizontalScale (1.0f);

    languageChanged();
    finishSetup();
    // the size the window had when the session was saved; anything that is no size is ignored
    const int width = proc.getState().state.getProperty (ids::editorWidth), height = proc.getState().state.getProperty (ids::editorHeight);
    if (width > 0 && height > 0)
        setSize (juce::jlimit (kBaseWidth * 3 / 4, kMaxWidth * 2, width), juce::jlimit (540, 1440, height));
    refresh();
    storeSize = true;
    startTimerHz (25);
}

void RigChainEditor::resized()
{
    OfxEditorBase::resized();
    if (storeSize)
    {
        proc.getState().state.setProperty (ids::editorWidth, getWidth(), nullptr);
        proc.getState().state.setProperty (ids::editorHeight, getHeight(), nullptr);
    }
}

void RigChainEditor::layoutWidthChanged (int width)
{
    const int extra = width - kBaseWidth; // the two sections and the amp grow, what is right of them moves
    header.setBounds (0, 0, width, 40);
    prePanel.setBounds (10, 46, 960 + extra, 230);
    ampPanel.setBounds (10, 292, 960 + extra, 140);
    loopPanel.setBounds (10, 458, 960 + extra, 230);
    cabPanel.setBounds (984 + extra, 458, 128, 230);
    flow.setBounds (0, 0, width, 720);
    flow.repaint();
    for (int s = 0; s < 2; ++s)
    {
        auto& row = rows[(size_t) s];
        row.view.setBounds (kBoxX, s == 0 ? kPreY : kLoopY, kViewW + extra, 200 + kScrollBar + 1);
        const int titleY = (s == 0 ? prePanel : loopPanel).getY() + 3;
        row.caption.setBounds (806 + extra, titleY, 120, 18);
        row.places.setBounds (928 + extra, titleY, 34, 18);
    }
    ampPicker.setBounds (136, 344, 362 + extra, 30);
    for (int i = 0; i < (int) ampKnobs.size(); ++i)
        ampKnobs[(size_t) i]->setBounds (522 + extra + i * 88, 312, 80, 114);
    ampEq.setBounds (710 + extra, 292, 58, 20); // above the mid knob
    notice.setBounds (0, 0, width, 720);
    inMeter.setBounds (1020 + extra, 70, 56, 200);
    outMeter.setBounds (1020 + extra, 296, 56, 136);
    cabPicker.setBounds (992 + extra, 556, 112, 30);
    cabHint.setBounds (988 + extra, 592, 120, 80);
    refresh(); // the strips are never narrower than their view
}

RigChainEditor::~RigChainEditor() { stopTimer(); }

void RigChainEditor::languageChanged()
{
    ampPower.setTooltip (tr ("rig.amp.on"));
    cabHint.setText (tr ("rig.cabHint"), juce::dontSendNotification);
    for (auto& row : rows)
        row.caption.setText (tr ("rig.places").toUpperCase(), juce::dontSendNotification);
}

void RigChainEditor::refresh()
{
    for (int section = 0; section < 2; ++section)
    {
        const int first = section * kPlaces, places = proc.getPlaces (section);
        std::array<int, kPlaces> types {};
        int last = -1;
        for (int i = 0; i < kPlaces; ++i)
            if ((types[(size_t) i] = proc.getPedal (first + i).type) != Empty)
                last = i;
        // the pedals (with the gaps between them), then an empty box for every place left
        const int count = last + 1 + places - proc.getUsedPlaces (section);
        auto& row = rows[(size_t) section];
        int x = 0;
        for (int i = 0; i < kPlaces; ++i)
        {
            auto& box = *boxes[(size_t) (first + i)];
            box.setVisible (i < count);
            if (i < count)
            {
                const int width = pedalWidth (types[(size_t) i]) * kBoxStep - 8;
                box.setBounds (x, 0, width, 200);
                x += width + 8;
            }
            box.refresh (i <= last + 1);
        }
        row.strip.setSize (juce::jmax (row.view.getWidth(), x - 8), 200);
        row.places.setButtonText (juce::String (places));
    }
    for (size_t i = 1; i <= 3; ++i) // bass, mid, treble: still movable, but they do nothing while the EQ is off
        ampKnobs[i]->setAlpha (proc.getState().getRawParameterValue (ids::ampEqOn)->load() > 0.5f ? 1.0f : 0.45f);
    setFileState (ampPicker, proc.getAmpFile(), proc.getAmpFileStatus());
    setFileState (cabPicker, proc.getCabFile(), proc.getCabFileStatus());
}

void RigChainEditor::showPlacesMenu (int section)
{
    auto& button = rows[(size_t) section].places;
    const int current = proc.getPlaces (section);
    juce::PopupMenu menu;
    for (int n = 1; n <= kPlaces; ++n)
        menu.addItem (n, juce::String (n), true, n == current);
    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<RigChainEditor> self (this);
    menu.showMenuAsync (menuOptions (button).withMaximumNumColumns (1), [self, section] (int result)
    {
        if (self != nullptr && result > 0)
            self->choosePlaces (section, result);
    });
}

void RigChainEditor::choosePlaces (int section, int places)
{
    if (proc.setPlaces (section, places))
    {
        refresh();
        return;
    }
    int pedals = 0, needed = 0;
    for (int i = 0; i < kPlaces; ++i)
        if (const int type = proc.getPedal (section * kPlaces + i).type; type != Empty)
        {
            ++pedals;
            needed += pedalWidth (type);
        }
    auto holds = pedals == 1 ? tr ("rig.notice.one")
                 : tr (needed > pedals ? "rig.notice.wide" : "rig.notice.holds").replace ("%1", juce::String (pedals));
    showNotice (holds.replace ("%2", juce::String (needed)) + " " + tr ("rig.notice.remove"));
}

void RigChainEditor::reveal (int position)
{
    const auto box = boxes[(size_t) position]->getBounds();
    auto& view = rows[(size_t) (position / kPlaces)].view;
    const int x = view.getViewPositionX();
    if (box.getX() < x)
        view.setViewPosition (box.getX(), 0);
    else if (box.getRight() > x + view.getViewWidth())
        view.setViewPosition (box.getRight() - view.getViewWidth(), 0);
}

void RigChainEditor::timerCallback()
{
    refresh();
    if (isDragAndDropActive()) // a pedal held near an end of a row scrolls it
        for (auto& row : rows)
        {
            const auto at = row.view.getLocalPoint (nullptr, juce::Desktop::getMousePosition());
            if (row.view.getLocalBounds().contains (at))
                row.view.autoScroll (at.x, at.y, 40, 14);
        }
    auto& m = proc.getMeters();
    inMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    inMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    outMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    outMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}

juce::AudioProcessorEditor* RigChainProcessor::createEditor()
{
    return new RigChainEditor (*this);
}
} // namespace ofx::rigchain
