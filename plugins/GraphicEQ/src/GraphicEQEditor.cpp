#include "GraphicEQEditor.h"

#include <ofx/core/ParamHelpers.h>

#include <cmath>
#include <cstring>

namespace ofx::graphiceq
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour accent { 0xffd9a44a }; // Graphic EQ accent: amber

    juce::String bandLabel (double hz)
    {
        if (hz >= 1000.0)
        {
            const double k = hz / 1000.0;
            const int decimals = std::abs (k - std::round (k)) < 0.005 ? 0 : (k < 10.0 && std::abs (k * 10.0 - std::round (k * 10.0)) > 0.05 ? 2 : 1);
            return juce::String (k, decimals) + "k";
        }
        return juce::String (hz, hz >= 100.0 || std::abs (hz - std::round (hz)) < 0.05 ? 0 : 1);
    }
} // namespace

// =========================================================================================== display
ResponseDisplay::ResponseDisplay (GraphicEQProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    proc.readSettings (settings);
}

void ResponseDisplay::setShownSet (int set)
{
    shown = juce::jlimit (0, kNumSets - 1, set);
    valid = false;
    refresh();
}

float ResponseDisplay::freqToX (double hz) const
{
    const auto r = getLocalBounds().toFloat().reduced (30.0f, 8.0f);
    return r.getX() + freqScale.toNorm (hz) * r.getWidth();
}

float ResponseDisplay::dbToY (double db) const
{
    const auto r = getLocalBounds().toFloat().reduced (30.0f, 8.0f);
    const double lim = (double) settings.rangeDb + 2.0;
    return r.getBottom() - (float) ((db + lim) / (2.0 * lim)) * r.getHeight();
}

juce::Path ResponseDisplay::buildPath (int set, bool&) const
{
    juce::Path p;
    const double fs = proc.getCurrentSampleRate();
    const auto r = getLocalBounds().toFloat().reduced (30.0f, 8.0f);
    const int points = juce::jmax (16, (int) r.getWidth() / 3);
    for (int i = 0; i < points; ++i)
    {
        const double f = freqScale.fromNorm ((float) i / (float) (points - 1));
        const double db = responseDb (settings, set, fs, f, true);
        const float x = r.getX() + (float) i / (float) (points - 1) * r.getWidth();
        const float y = juce::jlimit (r.getY() - 4.0f, r.getBottom() + 4.0f, dbToY (db));
        if (i == 0)
            p.startNewSubPath (x, y);
        else
            p.lineTo (x, y);
    }
    return p;
}

void ResponseDisplay::refresh()
{
    Settings s;
    proc.readSettings (s);
    if (valid && std::memcmp (&s, &settings, sizeof (Settings)) == 0)
        return;
    settings = s;
    valid = true;
    bool dummy = false;
    pathShown = buildPath (shown, dummy);
    pathOther = settings.link == kLinked ? juce::Path() : buildPath (1 - shown, dummy);
    repaint();
}

void ResponseDisplay::paint (juce::Graphics& g)
{
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    const auto r = getLocalBounds().toFloat().reduced (30.0f, 8.0f);

    g.setFont (juce::Font (9.0f));
    static const double lines[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (double f : lines)
    {
        const float x = freqToX (f);
        g.setColour (border.withAlpha (0.7f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        const juce::String label = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);
        g.drawText (label, (int) x - 14, (int) r.getBottom() - 11, 28, 11, juce::Justification::centred, false);
    }
    const int top = settings.rangeDb > 18 ? settings.rangeDb / 12 * 12 : settings.rangeDb;
    for (int db = -top; db <= top; db += (settings.rangeDb > 18 ? 12 : 6))
    {
        const float y = dbToY (db);
        g.setColour (border.withAlpha (db == 0 ? 1.0f : 0.5f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), 0, (int) y - 6, 26, 12, juce::Justification::centredRight, false);
    }

    g.saveState();
    g.reduceClipRegion (getLocalBounds());
    if (! pathOther.isEmpty())
    {
        g.setColour (textDim.withAlpha (0.55f));
        g.strokePath (pathOther, juce::PathStrokeType (1.2f));
    }
    if (! pathShown.isEmpty())
    {
        g.setColour (accent);
        g.strokePath (pathShown, juce::PathStrokeType (2.0f));
        // one mark per band, at its frequency and slider gain
        for (int b = 0; b < settings.bands; ++b)
        {
            const double db = effectiveGainDb (settings.gain[shown][b], settings.scalePercent, settings.rangeDb);
            const auto dot = juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ freqToX (settings.freq[b]), dbToY (db) });
            g.setColour (background);
            g.fillEllipse (dot.expanded (1.0f));
            g.setColour (text);
            g.fillEllipse (dot);
        }
    }
    g.restoreState();
}

// =========================================================================================== sliders
SliderBank::SliderBank (GraphicEQProcessor& p) : state (p.getState())
{
    for (auto& sl : sliders)
    {
        sl.setSliderStyle (juce::Slider::LinearVertical);
        sl.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        sl.setColour (juce::Slider::thumbColourId, accent);
        sl.setColour (juce::Slider::trackColourId, accent.withAlpha (0.6f));
        sl.setColour (juce::Slider::backgroundColourId, panelRaised);
        sl.setPopupDisplayEnabled (true, true, nullptr);
        sl.setDoubleClickReturnValue (true, 0.0);
        sl.onValueChange = [this] { repaint(); };
        addChildComponent (sl);
    }
    ValueBox::Look look;
    look.accent = accent;
    for (int b = 0; b < kMaxBands; ++b)
    {
        freqBoxes[b] = std::make_unique<ValueBox> (state, ids::freq (b), look);
        freqBoxes[b]->lowestDrag = state.getParameter (ids::freq (b))->convertTo0to1 (20.0f);
        freqBoxes[b]->format = [] (float hz) { return bandLabel (hz); };
        freqBoxes[b]->effective = [this, b] (float v) { return (float) resolveFrequency (v, count, b); };
        addChildComponent (*freqBoxes[b]);
    }
    bind (0);
}

void SliderBank::bind (int set)
{
    if (set == boundSet)
        return;
    boundSet = set;
    for (int b = 0; b < kMaxBands; ++b)
    {
        attachments[b].reset();
        attachments[b] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, ids::band (b, set),
                                                                                                  sliders[b]);
    }
    setRangeDb (rangeDb);
}

void SliderBank::setRangeDb (int r)
{
    rangeDb = r;
    for (auto& sl : sliders)
        sl.setRange (-(double) r, (double) r, 0.1);
    repaint();
}

void SliderBank::update (const Settings& s)
{
    if (s.bands == count)
        return;
    count = s.bands;
    for (int b = 0; b < kMaxBands; ++b)
    {
        sliders[b].setVisible (b < count);
        freqBoxes[b]->setVisible (b < count);
    }
    resized();
    repaint();
}

juce::Rectangle<int> SliderBank::cell (int band) const
{
    // few bands: wider columns, but kept together in the middle
    const float w = juce::jmin (92.0f, (float) getWidth() / (float) juce::jmax (1, count));
    const float left = 0.5f * ((float) getWidth() - w * (float) count);
    const int x0 = juce::roundToInt (left + w * (float) band), x1 = juce::roundToInt (left + w * (float) (band + 1));
    return { x0, 0, x1 - x0, getHeight() };
}

void SliderBank::resized()
{
    for (int b = 0; b < count; ++b)
    {
        auto c = cell (b);
        freqBoxes[b]->setBounds (c.removeFromBottom (20).reduced (juce::jmax (1, (c.getWidth() - 56) / 2), 1));
        c.removeFromBottom (3);
        c.removeFromTop (16);
        sliders[b].setBounds (c.withSizeKeepingCentre (juce::jmin (46, c.getWidth()), c.getHeight()));
    }
}

void SliderBank::paint (juce::Graphics& g)
{
    g.setFont (juce::Font (count > 24 ? 10.0f : 11.0f));
    for (int b = 0; b < count; ++b)
    {
        const double v = sliders[b].getValue();
        const bool flat = std::abs (v) < 0.05;
        g.setColour (flat ? textDim : text);
        g.drawText (flat ? juce::String ("0") : (v > 0.0 ? "+" : "") + juce::String (v, 1), cell (b).removeFromTop (14),
                    juce::Justification::centred, false);
    }
}

// =========================================================================================== editor
GraphicEQEditor::GraphicEQEditor (GraphicEQProcessor& p)
    : OfxEditorBase (p, 1100, 600),
      proc (p),
      header (p.getState(), p.getPresets(), "GraphicEQ", accent),
      display (p),
      bank (p),
      linkChoice (p.getState(), ids::linkMode, "graphiceq.link"),
      rangeChoice (p.getState(), ids::range, "graphiceq.range"),
      qModeChoice (p.getState(), ids::qMode, "graphiceq.qmode"),
      qKnob (p.getState(), ids::q, "graphiceq.q", accent),
      scaleKnob (p.getState(), ids::scale, "graphiceq.scale", accent),
      outKnob (p.getState(), ids::outGain, "graphiceq.out", accent),
      hpfKnob (p.getState(), ids::hpf, "graphiceq.hpf", accent),
      lpfKnob (p.getState(), ids::lpf, "graphiceq.lpf", accent),
      inMeter (OfxMeter::Kind::Level, 2, "graphiceq.in.meter"),
      outMeter (OfxMeter::Kind::Level, 2, "graphiceq.out.meter")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1100, 40);

    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (countLabel, 8, 46, 80, 12);
    place (countBox, 8, 58, 80, 22);
    place (rangeChoice, 96, 46, 96, 34);
    place (linkChoice, 200, 46, 118, 34);
    place (qModeChoice, 326, 46, 140, 34);
    place (setAButton, 490, 56, 130, 24);
    place (setBButton, 626, 56, 130, 24);
    place (flattenButton, 780, 56, 100, 24);
    place (resetFreqButton, 888, 56, 130, 24);
    place (hintLabel, 560, 524, 532, 18);
    place (freqHintLabel, 560, 544, 532, 18);
    for (auto* l : { &hintLabel, &freqHintLabel, &countLabel })
    {
        l->setJustificationType (l == &countLabel ? juce::Justification::centredLeft : juce::Justification::centredRight);
        l->setFont (juce::Font (l == &countLabel ? 10.0f : 11.0f));
        l->setBorderSize ({ 0, 0, 0, 0 });
        l->setColour (juce::Label::textColourId, textDim);
        l->setInterceptsMouseClicks (false, false);
    }
    for (int i = 0; i < kNumCounts; ++i)
        countBox.addItem (juce::String (kCounts[i]), i + 1);
    countBox.onChange = [this]
    {
        proc.changeBandCount (countBox.getSelectedId() - 1);
        timerCallback();
    };
    resetFreqButton.onClick = [this] { proc.resetFrequencies(); };

    place (display, 8, 88, 990, 170);
    place (bank, 8, 264, 990, 232);
    place (inMeter, 1004, 264, 46, 206);
    place (outMeter, 1052, 264, 46, 206);

    place (qKnob, 8, 504, 70, 90);
    place (scaleKnob, 84, 504, 70, 90);
    place (outKnob, 160, 504, 70, 90);
    place (hpfKnob, 260, 504, 70, 90);
    place (lpfKnob, 336, 504, 70, 90);

    setAButton.setClickingTogglesState (false);
    setBButton.setClickingTogglesState (false);
    setAButton.onClick = [this] { showSet (0); };
    setBButton.onClick = [this] { showSet (1); };
    flattenButton.onClick = [this]
    {
        if (auto* prm = proc.getState().getParameter (ids::flatten))
            prm->setValueNotifyingHost (1.0f);
    };

    updateTexts();
    showSet (0);
    Settings s;
    proc.readSettings (s);
    showBandCount (s.bands);
    finishSetup();
    timerCallback();
    startTimerHz (30);
}

GraphicEQEditor::~GraphicEQEditor()
{
    stopTimer();
}

void GraphicEQEditor::showSet (int set)
{
    shownSet = set;
    bank.bind (set);
    display.setShownSet (set);
    setAButton.setToggleState (set == 0, juce::dontSendNotification);
    setBButton.setToggleState (set == 1, juce::dontSendNotification);
    setAButton.setColour (juce::TextButton::buttonColourId, set == 0 ? accent.withAlpha (0.55f) : panelRaised);
    setBButton.setColour (juce::TextButton::buttonColourId, set == 1 ? accent.withAlpha (0.55f) : panelRaised);
}

void GraphicEQEditor::showBandCount (int count)
{
    Settings s;
    proc.readSettings (s);
    bank.update (s);
    shownCount = count;
    for (int i = 0; i < kNumCounts; ++i)
        if (kCounts[i] == count)
            countBox.setSelectedId (i + 1, juce::dontSendNotification);
}

void GraphicEQEditor::updateTexts()
{
    setAButton.setButtonText (tr ("graphiceq.setA"));
    setBButton.setButtonText (tr ("graphiceq.setB"));
    flattenButton.setButtonText (tr ("graphiceq.flatten"));
    resetFreqButton.setButtonText (tr ("graphiceq.resetFreq"));
    countLabel.setText (tr ("graphiceq.bands"), juce::dontSendNotification);
    freqHintLabel.setText (tr ("graphiceq.hint.freq"), juce::dontSendNotification);
    Settings s;
    proc.readSettings (s);
    const char* key = s.link == kLinked ? "graphiceq.hint.linked" : (s.link == kLeftRight ? "graphiceq.hint.lr" : "graphiceq.hint.ms");
    hintLabel.setText (tr (key), juce::dontSendNotification);
}

void GraphicEQEditor::languageChanged()
{
    updateTexts();
}

void GraphicEQEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    inMeter.setValue (0, level (kMeterInL));
    inMeter.setValue (1, level (kMeterInR));
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
}

void GraphicEQEditor::timerCallback()
{
    refreshFromMeters();
    Settings s;
    proc.readSettings (s);
    if (s.rangeDb != shownRange)
    {
        shownRange = s.rangeDb;
        bank.setRangeDb (s.rangeDb);
    }
    if (s.bands != shownCount)
        showBandCount (s.bands);
    if (s.link != shownLink)
    {
        shownLink = s.link;
        setBButton.setEnabled (s.link != kLinked);
        if (s.link == kLinked && shownSet != 0)
            showSet (0);
        updateTexts();
    }
    display.refresh();
}
} // namespace ofx::graphiceq
