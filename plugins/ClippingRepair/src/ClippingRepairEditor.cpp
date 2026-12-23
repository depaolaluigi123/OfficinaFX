#include "ClippingRepairEditor.h"

#include "ClippingRepairIds.h"

namespace ofx::clippingrepair
{
using namespace gui;
using namespace gui::theme;

namespace
{
    constexpr int kW = 720, kH = 400;
} // namespace

// =========================================================================================== level view
LevelView::LevelView (ClippingRepairProcessor& p, juce::RangedAudioParameter& t) : proc (p), param (t)
{
    refresh();
}

void LevelView::refresh()
{
    proc.copyHistogram (positive, negative);
    repaint();
}

juce::Rectangle<float> LevelView::plot() const
{
    return getLocalBounds().toFloat().reduced (10.0f, 8.0f).withTrimmedBottom (14.0f);
}

float LevelView::xOfDb (double db) const
{
    const auto r = plot();
    return r.getX() + r.getWidth() * (float) ((db - kViewLoDb) / (kViewHiDb - kViewLoDb));
}

double LevelView::dbOfX (float x) const
{
    const auto r = plot();
    return kViewLoDb + (double) ((x - r.getX()) / r.getWidth()) * (kViewHiDb - kViewLoDb);
}

double LevelView::thresholdDb() const
{
    return (double) param.convertFrom0to1 (param.getValue());
}

bool LevelView::nearLine (float x) const
{
    return std::abs (x - xOfDb (thresholdDb())) <= 7.0f;
}

void LevelView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    const auto r = plot();
    const float centre = r.getCentreY(), half = r.getHeight() * 0.5f;
    const double th = thresholdDb();
    const float xt = xOfDb (th);

    // the part that is treated
    g.setColour (copper.withAlpha (0.13f));
    g.fillRect (juce::Rectangle<float> (xt, r.getY(), juce::jmax (0.0f, r.getRight() - xt), r.getHeight()));

    // grid and labels
    g.setFont (juce::Font (10.0f));
    for (int db = -36; db <= 3; db += (db < 0 ? 6 : 3))
    {
        const float x = xOfDb ((double) db);
        g.setColour (border);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (db > 0 ? "+" + juce::String (db) : juce::String (db),
                    juce::Rectangle<float> (30.0f, 13.0f).withCentre ({ x, r.getBottom() + 8.0f }), juce::Justification::centred, false);
    }
    g.setColour (border.brighter (0.25f));
    g.drawHorizontalLine ((int) centre, r.getX(), r.getRight());
    g.setColour (textDim);
    g.drawText ("+", juce::Rectangle<float> (r.getX() + 3.0f, r.getY() + 1.0f, 12.0f, 12.0f), juce::Justification::centred, false);
    g.drawText ("-", juce::Rectangle<float> (r.getX() + 3.0f, r.getBottom() - 13.0f, 12.0f, 12.0f), juce::Justification::centred, false);

    // bars: log scale, positive up, negative down
    const int first = histBinOf (kViewLoDb), last = histBinOf (kViewHiDb);
    std::uint32_t most = 1;
    for (int b = first; b <= last; ++b)
        most = std::max ({ most, positive[(size_t) b], negative[(size_t) b] });
    const float scale = (half - 3.0f) / std::log1p ((float) most);
    const auto below = sage.withAlpha (0.85f);
    const auto above = copper;
    for (int b = first; b <= last; ++b)
    {
        const double lo = histBinLowDb (b);
        const float x0 = xOfDb (lo), x1 = xOfDb (lo + kHistStepDb);
        g.setColour (x0 >= xt - 0.5f ? above : below);
        const float up = std::log1p ((float) positive[(size_t) b]) * scale;
        const float down = std::log1p ((float) negative[(size_t) b]) * scale;
        if (up > 0.0f)
            g.fillRect (x0, centre - up, x1 - x0, up);
        if (down > 0.0f)
            g.fillRect (x0, centre, x1 - x0, down);
    }

    // threshold line, handle and value
    g.setColour (copper);
    g.drawLine (xt, r.getY(), xt, r.getBottom(), dragging ? 2.5f : 1.6f);
    juce::Path handle;
    handle.addTriangle (xt - 5.0f, r.getY(), xt + 5.0f, r.getY(), xt, r.getY() + 7.0f);
    g.fillPath (handle);
    const auto label = param.getText (param.getValue(), 12);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const float w = (float) g.getCurrentFont().getStringWidth (label) + 10.0f;
    const float lx = xt + 6.0f + w > r.getRight() ? xt - 6.0f - w : xt + 6.0f;
    const juce::Rectangle<float> box (lx, r.getY() + 3.0f, w, 16.0f);
    g.setColour (panelRaised);
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (copper);
    g.drawRoundedRectangle (box, 3.0f, 1.0f);
    g.setColour (text);
    g.drawText (label, box, juce::Justification::centred, false);
}

void LevelView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (nearLine (e.position.x) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void LevelView::dragTo (float x)
{
    const double db = juce::jlimit (kMinThresholdDb, kMaxThresholdDb, std::round (dbOfX (x) * 10.0) / 10.0);
    param.setValueNotifyingHost (param.convertTo0to1 ((float) db));
    repaint();
}

void LevelView::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || ! nearLine (e.position.x))
        return;
    dragging = true;
    param.beginChangeGesture();
    dragTo (e.position.x);
}

void LevelView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        dragTo (e.position.x);
}

void LevelView::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;
    dragging = false;
    param.endChangeGesture();
    repaint();
}

void LevelView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! nearLine (e.position.x))
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.getDefaultValue());
    param.endChangeGesture();
    repaint();
}

// =========================================================================================== info line
void InfoLine::setTexts (const juce::String& left, const juce::String& right)
{
    if (left == leftText && right == rightText)
        return;
    leftText = left;
    rightText = right;
    repaint();
}

void InfoLine::paint (juce::Graphics& g)
{
    g.setColour (panelRaised);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    g.setFont (juce::Font (12.0f));
    g.setColour (text);
    const auto inner = getLocalBounds().reduced (12, 0);
    const int leftWidth = juce::jmin (inner.getWidth(), g.getCurrentFont().getStringWidth (leftText) + 8);
    g.drawText (leftText, inner.withWidth (leftWidth), juce::Justification::centredLeft, true);
    g.setColour (copper);
    g.drawText (rightText, inner.withTrimmedLeft (leftWidth + 8), juce::Justification::centredRight, true);
}

// =========================================================================================== editor
ClippingRepairEditor::ClippingRepairEditor (ClippingRepairProcessor& p)
    : OfxEditorBase (p, kW, kH),
      proc (p),
      header (p.getState(), p.getPresets(), "Clipping Repair", copper),
      view (p, *p.getState().getParameter (ids::threshold)),
      pDetection ("dc.p.detection", copper),
      pRepair ("dc.p.repair", copper),
      pOutput ("dc.p.output", sage),
      pLevels ("dc.p.levels", sage),
      kThreshold (p.getState(), ids::threshold, "dc.k.threshold", copper),
      kStrength (p.getState(), ids::strength, "dc.k.strength", copper),
      kOutGain (p.getState(), ids::outGain, "dc.k.gain", sage),
      quality (p.getState(), ids::quality, "dc.c.quality"),
      monitor (p.getState(), ids::monitor, "dc.c.monitor"),
      mIn (OfxMeter::Kind::Level, 2, "m.in"),
      mOut (OfxMeter::Kind::Level, 2, "m.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, kW, 40);
    place (view, 8, 48, 596, 190);
    place (info, 8, 246, 596, 24);

    place (pDetection, 8, 278, 190, 114);
    place (findButton, 18, 310, 70, 28);
    place (kThreshold, 106, 304, 84, 86);

    place (pRepair, 206, 278, 200, 114);
    place (quality, 214, 306, 96, 40);
    place (kStrength, 316, 304, 84, 86);

    place (pOutput, 414, 278, 190, 114);
    place (kOutGain, 420, 304, 80, 86);
    place (monitor, 504, 306, 96, 40);

    place (pLevels, 612, 48, 100, 344);
    place (mIn, 620, 84, 38, 298);
    place (mOut, 664, 84, 38, 298);

    findButton.onClick = [this] { find(); };
    languageChanged();
    finishSetup();
    refresh();
    startTimerHz (30);
}

ClippingRepairEditor::~ClippingRepairEditor()
{
    stopTimer();
}

void ClippingRepairEditor::languageChanged()
{
    findButton.setButtonText (tr ("dc.find"));
    refresh();
}

void ClippingRepairEditor::find()
{
    Counts pos {}, neg {};
    proc.copyHistogram (pos, neg);
    const auto f = ClippingRepairProcessor::findClipping (pos, neg);
    if (f.found)
    {
        foundDb = std::round (f.thresholdDb * 10.0) / 10.0;
        search = Search::found;
        if (auto* prm = proc.getState().getParameter (ids::threshold))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) foundDb));
            prm->endChangeGesture();
        }
    }
    else
        search = Search::none;
    refresh();
}

void ClippingRepairEditor::refresh()
{
    auto& m = proc.getMeters();
    mIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    mIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));

    const float boost = m.take (kMeterBoost);
    if (boost > -100.0f)
    {
        boostShown = juce::jmax (0.0f, boost);
        boostAge = 0;
    }
    else if (++boostAge > 60)
        boostShown = -200.0f;

    view.refresh();

    const unsigned published = proc.getPublishCount();
    idleTicks = published == lastPublish ? idleTicks + 1 : 0;
    lastPublish = published;

    juce::String left, right;
    switch (search)
    {
        case Search::found: left = tr ("dc.info.found").replace ("{}", juce::String (foundDb, 1)); break;
        case Search::none: left = tr ("dc.info.none"); break;
        case Search::idle:
        default: left = tr ("dc.info.idle"); break;
    }
    const float percent = proc.getRepairedPercent();
    if (idleTicks < 15 && percent > 0.0f)
    {
        right = tr ("dc.info.repaired").replace ("{}", juce::String (percent, 1));
        if (boostShown > -100.0f)
            right += "  -  " + tr ("dc.info.peak").replace ("{}", juce::String (boostShown, 1));
    }
    info.setTexts (left, right);
}
} // namespace ofx::clippingrepair
