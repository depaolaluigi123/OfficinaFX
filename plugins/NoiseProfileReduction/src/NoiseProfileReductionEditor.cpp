#include "NoiseProfileReductionEditor.h"

#include <ofx/core/ParamHelpers.h>
#include <ofx/gui/GraphScale.h>

namespace ofx::noiseprofilereduction
{
using namespace gui;
using namespace gui::theme;

namespace
{
    constexpr int kW = 960, kH = 696;
    constexpr float kTopDb = 10.0f, kBottomDb = -160.0f;
    constexpr int kGraphTreble = 300, kGraphCurve = 258;

    void setReal (juce::AudioProcessorValueTreeState& st, const char* id, float real, bool gesture)
    {
        if (auto* p = st.getParameter (id))
        {
            if (gesture)
                p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (real));
            if (gesture)
                p->endChangeGesture();
        }
    }

    float readReal (juce::AudioProcessorValueTreeState& st, const char* id)
    {
        return st.getRawParameterValue (id)->load();
    }

    bool sameBand (const CurveBand& a, const CurveBand& b)
    {
        return a.on == b.on && a.type == b.type && a.freq == b.freq && a.gainDb == b.gainDb && a.q == b.q && a.slope == b.slope;
    }

    /** Short frequency for the strip: 440, 1.2k, 12k. */
    juce::String shortFrequency (double hz)
    {
        if (hz < 1000.0)
            return juce::String ((int) std::lround (hz));
        const double k = hz / 1000.0;
        return k < 10.0 ? juce::String (k, 1) + "k" : juce::String ((int) std::lround (k)) + "k";
    }

    juce::String choiceText (const juce::String& english)
    {
        const auto key = "choice." + english;
        return core::Translations::get().contains (key) ? tr (key) : english;
    }
} // namespace

juce::Colour pointColour (int point0)
{
    return juce::Colour::fromHSV (std::fmod ((float) point0 * 0.61803f + 0.08f, 1.0f), 0.55f, 0.95f, 1.0f);
}

// =========================================================================================== hint
void HintLine::setHint (const juce::String& key)
{
    if (key == hintKey)
        return;
    hintKey = key;
    repaint();
}

void HintLine::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (b, 4.0f);
    if (hintKey.isEmpty())
        return;
    g.setColour (text);
    g.setFont (juce::Font (12.0f));
    g.drawText (tr (hintKey), getLocalBounds().reduced (12, 0), juce::Justification::centredLeft, true);
}

// =========================================================================================== analyzer
AnalyzerView::AnalyzerView (NoiseProfileReductionProcessor& p) : proc (p), data (p.getAnalyzer())
{
    setInterceptsMouseClicks (false, true);
    input.fill ((float) kFloorDb);
    output.fill ((float) kFloorDb);
    profile.fill ((float) kFloorDb);

    const juce::String pm = juce::String::fromUTF8 ("\xc2\xb1");
    rangeBox.addItem (pm + "12 dB", 1);
    rangeBox.addItem (pm + "18 dB", 2);
    rangeBox.addItem (pm + "30 dB", 3);
    rangeBox.addItem (pm + "60 dB", 4);
    rangeBox.setSelectedId (3, juce::dontSendNotification);
    rangeBox.onChange = [this]
    {
        static const int values[] = { 12, 18, 30, 60 };
        rangeDb = values[juce::jlimit (0, 3, rangeBox.getSelectedId() - 1)];
        repaint();
    };
    addChildComponent (rangeBox);

    proc.readCurve (bands);
    for (int k = 0; k < kCurvePoints; ++k)
        if (bands[k].on)
        {
            selected = k;
            break;
        }
    refresh();
}

void AnalyzerView::resized()
{
    rangeBox.setBounds (getWidth() - 8 - 30 - 70 - 4, 10, 70, 20);
}

void AnalyzerView::setCurveMode (bool on)
{
    if (curveMode == on)
        return;
    curveMode = on;
    dragging = -1;
    hovering = false;
    setInterceptsMouseClicks (on, true);
    rangeBox.setVisible (on);
    curveDirty = true;
    repaint();
}

void AnalyzerView::setSelected (int point)
{
    selected = juce::jlimit (0, kCurvePoints - 1, point);
    repaint();
}

void AnalyzerView::setRangeDb (int db)
{
    const int values[] = { 12, 18, 30, 60 };
    for (int i = 0; i < 4; ++i)
        if (values[i] == db)
            rangeBox.setSelectedId (i + 1, juce::sendNotificationSync);
}

void AnalyzerView::refresh()
{
    const unsigned frames = data.frames.load();
    idleTicks = frames == lastFrames ? idleTicks + 1 : 0;
    lastFrames = frames;
    const bool idle = idleTicks > 8; // the host stopped calling the plugin: let the curves fall
    for (size_t p = 0; p < (size_t) kPoints; ++p)
    {
        auto follow = [idle] (float& shown, float value)
        {
            if (idle)
                value = (float) kFloorDb;
            shown += (value - shown) * (value > shown ? 0.45f : 0.12f);
        };
        follow (input[p], data.input[p].load (std::memory_order_relaxed));
        follow (output[p], data.output[p].load (std::memory_order_relaxed));
        profile[p] = data.profile[p].load (std::memory_order_relaxed);
    }
    if (curveMode)
    {
        proc.readCurve (bands);
        bool changed = curveDirty || plot() != lastPlot || rangeDb != lastRange || selected != lastSelected;
        for (int k = 0; k < kCurvePoints && ! changed; ++k)
            changed = ! sameBand (bands[k], shownBands[k]);
        if (changed)
            rebuildCurves();
    }
    repaint();
}

juce::Rectangle<float> AnalyzerView::graph() const
{
    auto r = getLocalBounds().toFloat().reduced (8.0f, 6.0f).withTrimmedLeft (30.0f).withTrimmedBottom (16.0f);
    if (curveMode)
        r = r.withTrimmedRight (30.0f);
    return r;
}

juce::Rectangle<float> AnalyzerView::plot() const
{
    return graph();
}

float AnalyzerView::freqToX (double hz) const
{
    const auto r = plot();
    return r.getX() + LogScale { kGraphLo, kGraphHi }.toNorm (hz) * r.getWidth();
}

double AnalyzerView::xToFreq (float x) const
{
    const auto r = plot();
    return LogScale { kGraphLo, kGraphHi }.fromNorm ((x - r.getX()) / juce::jmax (1.0f, r.getWidth()));
}

float AnalyzerView::dbToY (double db) const
{
    const auto r = plot();
    return r.getCentreY() - (float) (db / rangeDb) * r.getHeight() * 0.5f;
}

double AnalyzerView::yToDb (float y) const
{
    const auto r = plot();
    return (double) (r.getCentreY() - y) / (0.5 * r.getHeight()) * rangeDb;
}

juce::Point<float> AnalyzerView::nodePosition (int point) const
{
    const auto& b = bands[point];
    return { freqToX (b.freq), dbToY (curveTypeHasGain (b.type) ? b.gainDb : 0.0) };
}

int AnalyzerView::pointAt (juce::Point<float> p, float radius) const
{
    int best = -1;
    float bestDistance = radius;
    for (int i = 0; i < kCurvePoints; ++i)
    {
        if (! bands[i].on)
            continue;
        const float d = nodePosition (i).getDistanceFrom (p) - (i == selected ? 1.5f : 0.0f);
        if (d <= bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

juce::String AnalyzerView::noteName (double hz)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (hz <= 0.0)
        return {};
    const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0);
    const int n = (int) std::lround (midi);
    const int cents = (int) std::lround ((midi - n) * 100.0);
    const int octave = (int) std::floor (n / 12.0) - 1;
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (octave) + " " + (cents >= 0 ? "+" : "") + juce::String (cents) + " ct";
}

int AnalyzerView::addPointAt (juce::Point<float> p)
{
    if (! curveMode || ! plot().contains (p))
        return -1;
    proc.readCurve (bands);
    int freeBand = -1;
    for (int i = 0; i < kCurvePoints && freeBand < 0; ++i)
        if (! bands[i].on)
            freeBand = i;
    if (freeBand < 0)
        return -1;
    auto& st = proc.getState();
    const double limit = juce::jmin ((double) rangeDb, 50.0);
    setReal (st, ids::curve (freeBand, ids::cpType), (float) kBell, true);
    setReal (st, ids::curve (freeBand, ids::cpFreq), (float) juce::jlimit (10.0, 30000.0, xToFreq (p.x)), true);
    setReal (st, ids::curve (freeBand, ids::cpGain), (float) juce::jlimit (-limit, limit, yToDb (p.y)), true);
    setReal (st, ids::curve (freeBand, ids::cpQ), 1.0f, true);
    setReal (st, ids::curve (freeBand, ids::cpSlope), 1.0f, true);
    setReal (st, ids::curve (freeBand, ids::cpOn), 1.0f, true);
    selected = freeBand;
    proc.readCurve (bands);
    curveDirty = true;
    if (onSelect)
        onSelect (freeBand);
    repaint();
    return freeBand;
}

void AnalyzerView::removePoint (int point)
{
    if (point < 0 || point >= kCurvePoints)
        return;
    setReal (proc.getState(), ids::curve (point, ids::cpOn), 0.0f, true);
    proc.readCurve (bands);
    curveDirty = true;
    repaint();
}

void AnalyzerView::beginDrag (int point)
{
    if (dragging >= 0)
        endDrag();
    dragging = point;
    for (int param : { (int) ids::cpFreq, (int) ids::cpGain })
        if (auto* prm = proc.getState().getParameter (ids::curve (point, param)))
            prm->beginChangeGesture();
}

void AnalyzerView::dragTo (juce::Point<float> p)
{
    if (dragging < 0)
        return;
    proc.readCurve (bands);
    const double hz = juce::jlimit (10.0, 30000.0, xToFreq (p.x));
    setReal (proc.getState(), ids::curve (dragging, ids::cpFreq), (float) hz, false);
    if (curveTypeHasGain (bands[dragging].type))
    {
        const double shown = juce::jlimit ((double) -rangeDb, (double) rangeDb, yToDb (p.y));
        setReal (proc.getState(), ids::curve (dragging, ids::cpGain), (float) juce::jlimit (-50.0, 50.0, shown), false);
    }
    hoverHz = hz;
    hovering = true;
    proc.readCurve (bands);
}

void AnalyzerView::endDrag()
{
    if (dragging >= 0)
        for (int param : { (int) ids::cpFreq, (int) ids::cpGain })
            if (auto* prm = proc.getState().getParameter (ids::curve (dragging, param)))
                prm->endChangeGesture();
    dragging = -1;
}

void AnalyzerView::wheelPoint (int point, float deltaY, bool reversed)
{
    if (point < 0 || point >= kCurvePoints)
        return;
    const float q = (float) readReal (proc.getState(), ids::curve (point, ids::cpQ)) * std::pow (1.2f, deltaY * (reversed ? -4.0f : 4.0f));
    setReal (proc.getState(), ids::curve (point, ids::cpQ), juce::jlimit (0.025f, 40.0f, q), true);
    proc.readCurve (bands);
}

void AnalyzerView::mouseDown (const juce::MouseEvent& e)
{
    if (! curveMode)
        return;
    proc.readCurve (bands);
    const int hit = pointAt (e.position);
    if (hit < 0)
        return;
    selected = hit;
    beginDrag (hit);
    if (onSelect)
        onSelect (hit);
    repaint();
}

void AnalyzerView::mouseDrag (const juce::MouseEvent& e)
{
    dragTo (e.position);
}

void AnalyzerView::mouseUp (const juce::MouseEvent&)
{
    endDrag();
}

void AnalyzerView::mouseMove (const juce::MouseEvent& e)
{
    hovering = curveMode && plot().contains (e.position);
    hoverHz = xToFreq (e.position.x);
    hoverDb = yToDb (e.position.y);
}

void AnalyzerView::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
}

void AnalyzerView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! curveMode)
        return;
    proc.readCurve (bands);
    const int hit = pointAt (e.position);
    if (hit >= 0)
        removePoint (hit);
    else
        addPointAt (e.position);
}

void AnalyzerView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! curveMode)
        return;
    proc.readCurve (bands);
    int index = pointAt (e.position, 16.0f);
    if (index < 0)
        index = bands[selected].on ? selected : -1;
    wheelPoint (index, wheel.deltaY, wheel.isReversed);
}

void AnalyzerView::rebuildCurves()
{
    for (int k = 0; k < kCurvePoints; ++k)
        shownBands[k] = bands[k];
    lastPlot = plot();
    lastRange = rangeDb;
    lastSelected = selected;
    curveDirty = false;

    curve_detail::Sections sections[kCurvePoints];
    for (int k = 0; k < kCurvePoints; ++k)
        if (bands[k].on)
            sections[k] = curve_detail::design (bands[k]);

    curvePath.clear();
    selectedPath.clear();
    const auto r = lastPlot;
    if (r.getWidth() < 4.0f)
        return;
    bool first = true;
    for (float x = r.getX(); x <= r.getRight() + 0.5f; x += 2.0f)
    {
        const double hz = xToFreq (x);
        double sum = 0.0;
        for (int k = 0; k < kCurvePoints; ++k)
            if (bands[k].on)
                sum += curveSectionsDb (sections[k], hz / juce::jmax (1.0, bands[k].freq));
        sum = juce::jlimit (kCurveMinDb, kCurveMaxDb, sum);
        const float y = juce::jlimit (r.getY(), r.getBottom(), dbToY (sum));
        if (first)
            curvePath.startNewSubPath (x, y);
        else
            curvePath.lineTo (x, y);
        first = false;
    }
    if (bands[selected].on)
    {
        first = true;
        for (float x = r.getX(); x <= r.getRight() + 0.5f; x += 2.0f)
        {
            const double db = curveSectionsDb (sections[selected], xToFreq (x) / juce::jmax (1.0, bands[selected].freq));
            const float y = juce::jlimit (r.getY(), r.getBottom(), dbToY (db));
            if (first)
                selectedPath.startNewSubPath (x, y);
            else
                selectedPath.lineTo (x, y);
            first = false;
        }
        selectedPath.lineTo (r.getRight(), dbToY (0.0));
        selectedPath.lineTo (r.getX(), dbToY (0.0));
        selectedPath.closeSubPath();
    }
}

juce::Point<float> AnalyzerView::position (const Curve& db, int point) const
{
    const auto r = graph();
    const float level = juce::jlimit (kBottomDb - 5.0f, kTopDb + 5.0f, db[(size_t) point]);
    return { r.getX() + r.getWidth() * (float) point / (float) (kPoints - 1),
             juce::jmap (level, kBottomDb, kTopDb, r.getBottom(), r.getY()) };
}

juce::Path AnalyzerView::line (const Curve& db) const
{
    juce::Path path;
    path.startNewSubPath (position (db, 0));
    for (int p = 1; p < kPoints; ++p)
        path.lineTo (position (db, p));
    return path;
}

juce::Path AnalyzerView::area (const Curve& upper, const Curve* lower) const
{
    const auto r = graph();
    auto path = line (upper);
    for (int p = kPoints; --p >= 0;)
    {
        const auto top = position (upper, p);
        // never crosses the upper curve: where nothing is removed the area has no height
        path.lineTo (top.x, lower != nullptr ? juce::jmax (top.y, position (*lower, p).y) : juce::jmax (top.y, r.getBottom()));
    }
    path.closeSubPath();
    return path;
}

void AnalyzerView::paintCurveLayer (juce::Graphics& g)
{
    const auto r = plot();
    // scale of the curve, on the right
    g.setFont (juce::Font (10.0f));
    const int step = rangeDb / 3;
    for (int db = -rangeDb; db <= rangeDb; db += step)
    {
        const float y = dbToY (db);
        g.setColour (border.withAlpha (db == 0 ? 1.0f : 0.0f));
        if (db == 0)
            g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (db == 0 ? text : textDim);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (r.getRight() + 3.0f, y - 7.0f, 30.0f, 14.0f),
                    juce::Justification::centredLeft, false);
    }

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    if (bands[selected].on)
    {
        g.setColour (pointColour (selected).withAlpha (0.22f));
        g.fillPath (selectedPath);
    }
    g.setColour (text);
    g.strokePath (curvePath, juce::PathStrokeType (1.8f));
    g.restoreState();

    g.setFont (juce::Font (9.0f, juce::Font::bold));
    for (int i = 0; i < kCurvePoints; ++i)
    {
        if (! bands[i].on)
            continue;
        auto p = nodePosition (i);
        p.x = juce::jlimit (r.getX(), r.getRight(), p.x);
        p.y = juce::jlimit (r.getY(), r.getBottom(), p.y);
        const float rad = i == selected ? 8.5f : 7.0f;
        g.setColour (pointColour (i));
        g.fillEllipse (p.x - rad, p.y - rad, 2 * rad, 2 * rad);
        g.setColour (i == selected ? text : background);
        g.drawEllipse (p.x - rad, p.y - rad, 2 * rad, 2 * rad, 1.5f);
        g.setColour (background);
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - rad, p.y - rad, 2 * rad, 2 * rad), juce::Justification::centred, false);
    }

    if (hovering)
    {
        g.setFont (juce::Font (11.0f));
        g.setColour (text);
        const double shown = juce::jlimit ((double) -rangeDb, (double) rangeDb, hoverDb);
        g.drawText (core::formatFrequency ((float) hoverHz) + "   " + noteName (hoverHz) + "   " + (shown > 0.0 ? "+" : "")
                        + juce::String (shown, 1) + " dB",
                    juce::Rectangle<int> ((int) r.getX() + 6, (int) r.getBottom() - 18, 320, 14), juce::Justification::centredLeft, false);
    }
}

void AnalyzerView::paint (juce::Graphics& g)
{
    const auto r = graph();
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);

    g.setFont (juce::Font (10.0f));
    for (int db = 0; db > (int) kBottomDb; db -= 30)
    {
        const float y = juce::jmap ((float) db, kBottomDb, kTopDb, r.getBottom(), r.getY());
        g.setColour (border);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), juce::Rectangle<float> (4.0f, juce::jmax (2.0f, y - 7.0f), 30.0f, 14.0f), juce::Justification::centredRight, false);
    }
    const LogScale scale { kGraphLo, kGraphHi };
    for (int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
    {
        const float x = r.getX() + r.getWidth() * scale.toNorm (hz);
        g.setColour (border);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (hz >= 1000 ? juce::String (hz / 1000) + " kHz" : juce::String (hz) + " Hz",
                    juce::Rectangle<float> (50.0f, 14.0f).withCentre ({ x, r.getBottom() + 9.0f }), juce::Justification::centred, false);
    }

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (copper.withAlpha (0.4f));
    g.fillPath (area (input, &output));
    g.setColour (sage.withAlpha (0.3f));
    g.fillPath (area (output, nullptr));
    g.setColour (sage);
    g.strokePath (line (output), juce::PathStrokeType (1.2f));
    juce::Path dashed;
    const float dashes[] = { 6.0f, 4.0f };
    juce::PathStrokeType (1.6f).createDashedStroke (dashed, line (profile), dashes, 2);
    g.setColour (meterMid);
    g.fillPath (dashed);
    g.restoreState();

    if (curveMode)
        paintCurveLayer (g);

    // legend, in one row
    float x = r.getX() + 10.0f;
    g.setFont (juce::Font (11.0f));
    const std::pair<const char*, juce::Colour> legend[] = { { "np.curve.output", sage }, { "np.curve.removed", copper },
                                                            { "np.curve.profile", meterMid }, { "np.curve.points", text } };
    for (int i = 0; i < (curveMode ? 4 : 3); ++i)
    {
        const auto label = tr (legend[i].first);
        const float w = (float) g.getCurrentFont().getStringWidth (label) + 4.0f;
        g.setColour (legend[i].second);
        g.fillEllipse (x, r.getY() + 10.0f, 7.0f, 7.0f);
        g.setColour (text);
        g.drawText (label, juce::Rectangle<float> (x + 12.0f, r.getY() + 6.0f, w, 15.0f), juce::Justification::centredLeft, false);
        x += w + 30.0f;
    }
}

// =========================================================================================== strip
PointStrip::PointStrip (NoiseProfileReductionProcessor& p) : proc (p)
{
    proc.readCurve (bands);
}

void PointStrip::setSelected (int point)
{
    selected = point;
    repaint();
}

void PointStrip::refresh()
{
    proc.readCurve (bands);
    repaint();
}

int PointStrip::cellAt (juce::Point<int> p) const
{
    const int w = getWidth() / kCurvePoints;
    return w > 0 ? juce::jlimit (0, kCurvePoints - 1, p.x / w) : 0;
}

juce::Rectangle<int> PointStrip::dotArea (int cell) const
{
    const int x = (int) ((float) cell * (float) getWidth() / kCurvePoints);
    return { x, 0, 18, 20 };
}

void PointStrip::paint (juce::Graphics& g)
{
    const float w = (float) getWidth() / kCurvePoints;
    for (int i = 0; i < kCurvePoints; ++i)
    {
        const auto& b = bands[i];
        const auto cell = juce::Rectangle<float> (i * w, 0.0f, w, (float) getHeight()).reduced (1.5f);
        g.setColour (i == selected ? panelRaised : panel);
        g.fillRoundedRectangle (cell, 4.0f);
        g.setColour (i == selected ? pointColour (i) : border);
        g.drawRoundedRectangle (cell, 4.0f, i == selected ? 1.6f : 1.0f);

        g.setColour (pointColour (i).withAlpha (b.on ? 1.0f : 0.3f));
        g.fillEllipse (cell.getX() + 4.0f, cell.getY() + 4.0f, 9.0f, 9.0f);
        g.setColour (b.on ? text : textDim);
        g.setFont (juce::Font (10.5f, juce::Font::bold));
        g.drawText (juce::String (i + 1), (int) cell.getX() + 15, (int) cell.getY() + 2, (int) cell.getWidth() - 16, 13,
                    juce::Justification::centredLeft, false);
        g.setFont (juce::Font (9.5f));
        g.setColour (b.on ? textDim : textDim.withAlpha (0.5f));
        g.drawText (shortFrequency (b.freq), (int) cell.getX() + 1, (int) cell.getY() + 17, (int) cell.getWidth() - 2, 12,
                    juce::Justification::centred, false);
    }
}

void PointStrip::toggle (int cell)
{
    setReal (proc.getState(), ids::curve (cell, ids::cpOn), readReal (proc.getState(), ids::curve (cell, ids::cpOn)) > 0.5f ? 0.0f : 1.0f,
             true);
    proc.readCurve (bands);
    repaint();
}

void PointStrip::mouseDown (const juce::MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    selected = i;
    if (dotArea (i).contains (e.getPosition()))
        toggle (i);
    if (onSelect)
        onSelect (i);
    repaint();
}

void PointStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    toggle (cellAt (e.getPosition()));
}

// =========================================================================================== point panel
PointPanel::PointPanel (juce::AudioProcessorValueTreeState& s) : state (s)
{
    auto setupKnob = [this] (Knob& k, const juce::String& key)
    {
        k.key = key;
        k.label.setText (tr (key), juce::dontSendNotification);
        k.label.setFont (juce::Font (11.0f));
        k.label.setColour (juce::Label::textColourId, textDim);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setInterceptsMouseClicks (false, false);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k.slider.setColour (juce::Slider::textBoxTextColourId, text);
        k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.setVelocityModeParameters (1.0, 1, 0.0, false, juce::ModifierKeys::ctrlModifier);
        k.slider.setMouseDragSensitivity (180);
        addAndMakeVisible (k.label);
        addAndMakeVisible (k.slider);
    };
    setupKnob (freq, "np.pt.freq");
    setupKnob (gain, "np.pt.gain");
    setupKnob (q, "np.pt.q");

    auto setupCombo = [this] (Combo& c, const juce::String& key, std::initializer_list<const char*> items)
    {
        c.key = key;
        for (auto* i : items)
            c.english.add (i);
        c.label.setText (tr (key), juce::dontSendNotification);
        c.label.setFont (juce::Font (10.0f));
        c.label.setColour (juce::Label::textColourId, textDim);
        c.label.setInterceptsMouseClicks (false, false);
        fillCombo (c);
        addAndMakeVisible (c.label);
        addAndMakeVisible (c.box);
    };
    setupCombo (typeBox, "np.pt.type", { "Bell", "Low shelf", "High shelf", "Low cut", "High cut", "Notch", "Band-pass", "Tilt shelf" });
    setupCombo (slopeBox, "np.pt.slope", { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "30 dB/oct", "36 dB/oct", "48 dB/oct",
                                           "72 dB/oct", "96 dB/oct" });
    onButton.setButtonText (tr ("np.pt.on"));
    addAndMakeVisible (onButton);
    bind (0);
}

PointPanel::~PointPanel() = default;

void PointPanel::fillCombo (Combo& c)
{
    const int current = c.box.getSelectedItemIndex();
    c.box.clear (juce::dontSendNotification);
    for (int i = 0; i < c.english.size(); ++i)
        c.box.addItem (choiceText (c.english[i]), i + 1);
    c.box.setSelectedItemIndex (juce::jmax (0, current), juce::dontSendNotification);
}

void PointPanel::languageChanged()
{
    for (auto* c : { &typeBox, &slopeBox })
    {
        c->label.setText (tr (c->key), juce::dontSendNotification);
        fillCombo (*c);
    }
    for (auto* k : { &freq, &gain, &q })
        k->label.setText (tr (k->key), juce::dontSendNotification);
    onButton.setButtonText (tr ("np.pt.on"));
    repaint();
}

void PointPanel::bindKnob (Knob& k, int param, juce::Colour colour)
{
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (juce::Slider::textBoxHighlightColourId, colour.withAlpha (0.4f));
    const auto id = ids::curve (point, param);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, k.slider);
    // the attachment installs its own text functions: ours (with the unit) come after it
    if (auto* p = state.getParameter (id))
    {
        const auto unit = p->getLabel();
        k.slider.textFromValueFunction = [p, unit] (double v)
        {
            auto s = p->getText (p->convertTo0to1 ((float) v), 16);
            const bool endsWithWord = s.isEmpty() || juce::CharacterFunctions::isLetter (s.getLastCharacter());
            return unit.isNotEmpty() && ! endsWithWord ? s + " " + unit : s;
        };
        k.slider.valueFromTextFunction = [p] (const juce::String& t) { return (double) p->convertFrom0to1 (p->getValueForText (t)); };
        k.slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    }
    k.slider.updateText();
}

void PointPanel::bind (int b)
{
    point = juce::jlimit (0, kCurvePoints - 1, b);
    for (auto* k : { &freq, &gain, &q })
        k->attachment.reset();
    for (auto* c : { &typeBox, &slopeBox })
        c->attachment.reset();
    onAttachment.reset();

    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    const auto colour = pointColour (point);
    bindKnob (freq, ids::cpFreq, colour);
    bindKnob (gain, ids::cpGain, colour);
    bindKnob (q, ids::cpQ, colour);
    typeBox.attachment = std::make_unique<CA> (state, ids::curve (point, ids::cpType), typeBox.box);
    slopeBox.attachment = std::make_unique<CA> (state, ids::curve (point, ids::cpSlope), slopeBox.box);
    onButton.setColour (juce::ToggleButton::tickColourId, colour);
    onAttachment = std::make_unique<BA> (state, ids::curve (point, ids::cpOn), onButton);
    repaint();
}

void PointPanel::refreshEnabled (const CurveBand& b)
{
    gain.slider.setEnabled (curveTypeHasGain (b.type));
    slopeBox.box.setEnabled (curveTypeHasSlope (b.type));
}

void PointPanel::paint (juce::Graphics& g)
{
    g.setColour (pointColour (point));
    g.fillRoundedRectangle (0.0f, 9.0f, 3.0f, 10.0f, 1.5f);
    g.setColour (textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ((tr ("np.point") + " " + juce::String (point + 1)).toUpperCase(), 8, 6, 200, 16, juce::Justification::centredLeft, false);
}

void PointPanel::resized()
{
    onButton.setBounds (4, 36, 70, 22);
    auto place = [] (Combo& c, int x, int w)
    {
        c.label.setBounds (x, 24, w, 12);
        c.box.setBounds (x, 37, w, 22);
    };
    place (typeBox, 80, 116);
    place (slopeBox, 204, 100);
    auto knob = [] (Knob& k, int x, int w = 80)
    {
        k.label.setBounds (x, 22, w, 14);
        k.slider.setBounds (x, 36, w, 76);
    };
    knob (freq, 316);
    knob (gain, 400);
    knob (q, 484);
}

// =========================================================================================== editor
NoiseProfileReductionEditor::NoiseProfileReductionEditor (NoiseProfileReductionProcessor& p)
    : OfxEditorBase (p, kW, kH),
      proc (p),
      header (p.getState(), p.getPresets(), "Noise Profile Reduction", copper),
      analyzer (p),
      strip (p),
      noisePanel ("np.panel.noise", sage),
      cleanPanel ("np.panel.clean", copper),
      timePanel ("np.panel.time", copper),
      shapePanel ("np.panel.shape", sage),
      meterPanel ("np.panel.levels", sage),
      source (p.getState(), ids::source, "np.source"),
      detail (p.getState(), ids::resolution, "np.resolution"),
      listen (p.getState(), ids::monitor, "np.listen"),
      shapeSelect (p.getState(), ids::shapeMode, sage),
      pointPanel (p.getState()),
      threshold (p.getState(), ids::threshold, "np.threshold", copper),
      reduction (p.getState(), ids::reduction, "np.reduction", copper),
      attack (p.getState(), ids::attack, "np.attack", copper),
      release (p.getState(), ids::release, "np.release", copper),
      highFreq (p.getState(), ids::shelfFreq, "np.freq", sage),
      highGain (p.getState(), ids::shelfGain, "np.gain", sage),
      highWidth (p.getState(), ids::shelfWidth, "np.width", sage),
      removedMeter (OfxMeter::Kind::Level, 1, "np.meter.removed"),
      outputMeter (OfxMeter::Kind::Level, 2, "np.meter.output")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, kW, 40);
    place (analyzer, 8, 48, 944, kGraphTreble);
    place (strip, 8, 310, 944, 38);
    place (hint, 8, 354, 944, 24);

    place (shapePanel, 8, 384, 944, 118);
    place (shapeSelect, 18, 414, 150, 30);
    place (highFreq, 196, 394, 86, 100);
    place (highGain, 290, 394, 86, 100);
    place (highWidth, 384, 394, 86, 100);
    place (pointPanel, 176, 384, 770, 118);
    place (clearButton, 770, 432, 160, 28);

    place (noisePanel, 8, 510, 250, 178);
    place (source, 18, 534, 230, 40);
    place (learnButton, 18, 586, 150, 28);
    place (fileButton, 176, 586, 72, 28);
    place (detail, 18, 628, 230, 40);

    place (cleanPanel, 266, 510, 290, 178);
    place (threshold, 284, 532, 110, 90);
    place (reduction, 428, 532, 110, 90);
    place (listen, 284, 630, 254, 40);

    place (timePanel, 564, 510, 232, 178);
    place (attack, 586, 548, 90, 104);
    place (release, 684, 548, 90, 104);

    place (meterPanel, 804, 510, 148, 178);
    place (removedMeter, 826, 536, 32, 146);
    place (outputMeter, 898, 536, 32, 146);

    learnButton.onClick = [this]
    {
        proc.toggleLearn();
        refresh();
    };
    fileButton.onClick = [this] { showFileMenu(); };
    clearButton.onClick = [this] { clearCurve(); };
    analyzer.onSelect = [this] (int k) { selectPoint (k); };
    strip.onSelect = [this] (int k) { selectPoint (k); };

    languageChanged();
    selectPoint (analyzer.getSelected());
    applyMode (proc.getState().getRawParameterValue (ids::shapeMode)->load() > 0.5f);
    finishSetup();
    refresh();
    startTimerHz (30);
}

NoiseProfileReductionEditor::~NoiseProfileReductionEditor()
{
    stopTimer();
}

void NoiseProfileReductionEditor::selectPoint (int point)
{
    analyzer.setSelected (point);
    strip.setSelected (point);
    pointPanel.bind (point);
}

void NoiseProfileReductionEditor::clearCurve()
{
    auto& st = proc.getState();
    for (int k = 0; k < kCurvePoints; ++k)
        if (readReal (st, ids::curve (k, ids::cpOn)) > 0.5f)
            setReal (st, ids::curve (k, ids::cpOn), 0.0f, true);
    analyzer.refresh();
    strip.refresh();
}

void NoiseProfileReductionEditor::applyMode (bool curve)
{
    shownMode = curve ? 1 : 0;
    analyzer.setCurveMode (curve);
    analyzer.setBounds (8, 48, 944, curve ? kGraphCurve : kGraphTreble);
    strip.setVisible (curve);
    pointPanel.setVisible (curve);
    clearButton.setVisible (curve);
    for (auto* k : { &highFreq, &highGain, &highWidth })
        k->setVisible (! curve);
}

void NoiseProfileReductionEditor::languageChanged()
{
    learnButton.setButtonText (tr (proc.isLearnOn() ? "np.learning" : "np.learn"));
    fileButton.setButtonText (tr ("np.file"));
    clearButton.setButtonText (tr ("np.clearCurve"));
}

void NoiseProfileReductionEditor::showFileMenu()
{
    const int slot = (int) std::lround (proc.getState().getRawParameterValue (ids::source)->load());
    juce::PopupMenu menu;
    menu.addItem (tr ("np.save"), slot < kNumSlots && proc.hasProfile (slot), false, [this] { chooseFile (true); });
    menu.addItem (tr ("np.load"), [this] { chooseFile (false); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (fileButton));
}

void NoiseProfileReductionEditor::chooseFile (bool save)
{
    using Flags = juce::FileBrowserComponent;
    const auto folder = proc.getPresets().getUserFolder();
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (tr (save ? "np.save" : "np.load"),
                                                   save ? folder.getChildFile ("profile.ofxprofile") : folder, "*.ofxprofile");
    const int chooserFlags = save ? Flags::saveMode | Flags::canSelectFiles | Flags::warnAboutOverwriting
                           : Flags::openMode | Flags::canSelectFiles;
    chooser->launchAsync (chooserFlags, [self = juce::Component::SafePointer<NoiseProfileReductionEditor> (this), save] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (self == nullptr || file == juce::File())
            return;
        auto* param = self->proc.getState().getParameter (ids::source);
        int slot = (int) std::lround (param->convertFrom0to1 (param->getValue()));
        bool ok;
        if (save)
            ok = self->proc.saveProfile (slot, file.withFileExtension ("ofxprofile"));
        else
        {
            if (slot >= kNumSlots)
                slot = kProfileA;
            ok = self->proc.loadProfile (slot, file);
            if (ok)
                param->setValueNotifyingHost (param->convertTo0to1 ((float) slot));
        }
        if (! ok)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Noise Profile Reduction",
                                                    tr (save ? "np.saveError" : "np.loadError"));
    });
}

void NoiseProfileReductionEditor::refresh()
{
    auto& m = proc.getMeters();
    removedMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterRemoved)));
    outputMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    outputMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    const bool curve = proc.getState().getRawParameterValue (ids::shapeMode)->load() > 0.5f;
    if ((curve ? 1 : 0) != shownMode)
        applyMode (curve);
    analyzer.refresh();
    CurveBand bands[kCurvePoints];
    proc.readCurve (bands);
    int numOn = 0;
    for (const auto& b : bands)
        numOn += b.on ? 1 : 0;
    if (curve)
    {
        strip.refresh();
        pointPanel.refreshEnabled (bands[analyzer.getSelected()]);
    }

    const bool learning = proc.isLearnOn();
    blink = learning ? (blink + 1) % 30 : 0;
    const auto text = tr (learning ? "np.learning" : "np.learn");
    if (learnButton.getButtonText() != text)
        learnButton.setButtonText (text);
    learnButton.setColour (juce::TextButton::buttonColourId,
                           learning ? copper.darker (blink < 15 ? 0.2f : 0.6f) : panelRaised);

    const auto& state = proc.getState();
    const int selected = (int) std::lround (state.getRawParameterValue (ids::source)->load());
    const bool difference = state.getRawParameterValue (ids::monitor)->load() > 0.5f;
    juce::String key = learning ? "np.hint.learning"
                     : difference ? "np.hint.difference"
                     : selected >= kNumSlots ? "np.hint.builtIn"
                     : proc.hasProfile (selected) ? "np.hint.ready" : "np.hint.empty";
    if (curve && numOn == 0 && (key == "np.hint.builtIn" || key == "np.hint.ready"))
        key = "np.hint.curve";
    hint.setHint (key);
}
} // namespace ofx::noiseprofilereduction
