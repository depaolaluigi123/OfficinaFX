#include "BroadbandNoiseReducerGraph.h"

#include "BroadbandNoiseReducerIds.h"

#include <ofx/gui/GraphScale.h>
#include <ofx/gui/Theme.h>

namespace ofx::broadbandnoisereducer
{
using namespace gui::theme;

namespace
{
    juce::String freqText (double hz)
    {
        return hz >= 1000.0 ? juce::String (hz / 1000.0, hz >= 10000.0 ? 1 : 2) + " kHz" : juce::String ((int) std::lround (hz)) + " Hz";
    }
    juce::String dbText (double v) { return v <= kNoLevelDb + 1.0 ? juce::String ("-") : juce::String (v, 1); }
} // namespace

BroadbandNoiseReducerGraph::BroadbandNoiseReducerGraph (BroadbandNoiseReducerProcessor& p) : proc (p), data (p.getAnalyzer())
{
    for (auto* a : { &input, &output, &noise, &line })
        a->fill ((float) kNoLevelDb);
    reduction.fill (0.0f);
    settings = proc.readSettings();
    refresh();
}

juce::Rectangle<float> BroadbandNoiseReducerGraph::plot() const
{
    return getLocalBounds().toFloat().reduced (6.0f, 6.0f).withTrimmedLeft (30.0f).withTrimmedRight (34.0f).withTrimmedBottom (14.0f);
}

float BroadbandNoiseReducerGraph::freqToX (double hz) const
{
    const auto r = plot();
    return r.getX() + gui::LogScale { kGraphLo, kGraphHi }.toNorm (hz) * r.getWidth();
}

double BroadbandNoiseReducerGraph::xToFreq (float x) const
{
    const auto r = plot();
    return gui::LogScale { kGraphLo, kGraphHi }.fromNorm (juce::jlimit (0.0f, 1.0f, (x - r.getX()) / juce::jmax (1.0f, r.getWidth())));
}

float BroadbandNoiseReducerGraph::levelToY (double db) const
{
    const auto r = plot();
    return r.getBottom() - (float) ((db - kBottomDb) / (kTopDb - kBottomDb)) * r.getHeight();
}

float BroadbandNoiseReducerGraph::reductionToY (double redDb) const
{
    const auto r = plot();
    return r.getY() + (float) (redDb / kReductionRange) * r.getHeight();
}

double BroadbandNoiseReducerGraph::yToReduction (float y) const
{
    const auto r = plot();
    return juce::jlimit (0.0, kReductionRange, (double) (y - r.getY()) / juce::jmax (1.0, (double) r.getHeight()) * kReductionRange);
}

juce::Point<float> BroadbandNoiseReducerGraph::markerPosition (int band) const
{
    const double f = settings.bandFreq[band];
    return { freqToX (f), reductionToY (shapeAt (settings, f).redDb) };
}

int BroadbandNoiseReducerGraph::markerAt (juce::Point<float> p, float radius) const
{
    int best = -1;
    float bestD = radius;
    for (int b = 0; b < 5; ++b)
    {
        const float d = markerPosition (b).getDistanceFrom (p);
        if (d <= bestD)
        {
            bestD = d;
            best = b;
        }
    }
    return best;
}

void BroadbandNoiseReducerGraph::refresh()
{
    settings = proc.readSettings();
    source = data.source.load (std::memory_order_relaxed);
    for (size_t p = 0; p < (size_t) kPoints; ++p)
    {
        auto follow = [] (float& shown, float value)
        {
            if (shown <= (float) kNoLevelDb + 1.0f || value <= (float) kNoLevelDb + 1.0f)
                shown = value;
            else
                shown += (value - shown) * (value > shown ? 0.5f : 0.2f);
        };
        follow (input[p], data.input[p].load (std::memory_order_relaxed));
        follow (output[p], data.output[p].load (std::memory_order_relaxed));
        noise[p] = data.noise[p].load (std::memory_order_relaxed);
        const auto b = shapeAt (settings, graphFrequency ((int) p));
        reduction[p] = (float) b.redDb;
        // the engine compares the signal with noise x threshold: the line follows the knobs at once
        line[p] = source == 0 || noise[p] <= (float) kNoLevelDb + 1.0f ? (float) kNoLevelDb : noise[p] + (float) b.thrDb;
    }
    repaint();
}

juce::Path BroadbandNoiseReducerGraph::linePath (const std::array<float, kPoints>& v) const
{
    juce::Path path;
    const auto r = plot();
    for (int p = 0; p < kPoints; ++p)
    {
        const float x = r.getX() + r.getWidth() * (float) p / (kPoints - 1);
        const float y = juce::jlimit (r.getY() - 20.0f, r.getBottom() + 20.0f, levelToY (v[(size_t) p]));
        if (p == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    return path;
}

juce::Path BroadbandNoiseReducerGraph::areaPath (const std::array<float, kPoints>& upper, const std::array<float, kPoints>* lower) const
{
    auto path = linePath (upper);
    const auto r = plot();
    if (lower != nullptr)
        for (int p = kPoints - 1; p >= 0; --p)
        {
            const float x = r.getX() + r.getWidth() * (float) p / (kPoints - 1);
            path.lineTo (x, juce::jlimit (r.getY() - 20.0f, r.getBottom() + 20.0f, levelToY ((*lower)[(size_t) p])));
        }
    else
    {
        path.lineTo (r.getRight(), r.getBottom() + 20.0f);
        path.lineTo (r.getX(), r.getBottom() + 20.0f);
    }
    path.closeSubPath();
    return path;
}

void BroadbandNoiseReducerGraph::paint (juce::Graphics& g)
{
    const auto r = plot();
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);

    g.setFont (juce::Font (10.0f));
    for (int db = (int) kBottomDb; db <= (int) kTopDb; db += 20)
    {
        const float y = levelToY (db);
        g.setColour (border);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), juce::Rectangle<float> (2.0f, y - 7.0f, 26.0f, 14.0f), juce::Justification::centredRight, false);
    }
    for (int red = 0; red <= 60; red += 20)
    {
        g.setColour (text.withAlpha (0.7f));
        g.drawText (juce::String (-red), juce::Rectangle<float> (r.getRight() + 3.0f, reductionToY (red) - 7.0f, 30.0f, 14.0f),
                    juce::Justification::centredLeft, false);
    }
    for (int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
    {
        const float x = freqToX (hz);
        g.setColour (border);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (hz >= 1000 ? juce::String (hz / 1000) + "k" : juce::String (hz),
                    juce::Rectangle<float> (40.0f, 12.0f).withCentre ({ x, r.getBottom() + 8.0f }), juce::Justification::centred, false);
    }

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (copper.withAlpha (0.45f));
    g.fillPath (areaPath (input, &output));
    g.setColour (sage.withAlpha (0.3f));
    g.fillPath (areaPath (output, nullptr));
    g.setColour (sage);
    g.strokePath (linePath (output), juce::PathStrokeType (1.2f));
    g.setColour (textDim);
    g.strokePath (linePath (input), juce::PathStrokeType (0.8f));
    if (source != 0)
    {
        juce::Path dashed;
        const float dashes[] = { 6.0f, 4.0f };
        juce::PathStrokeType (1.6f).createDashedStroke (dashed, linePath (line), dashes, 2);
        g.setColour (meterMid);
        g.fillPath (dashed);
    }
    juce::Path red;
    for (int p = 0; p < kPoints; ++p)
    {
        const float x = r.getX() + r.getWidth() * (float) p / (kPoints - 1), y = reductionToY (reduction[(size_t) p]);
        if (p == 0) red.startNewSubPath (x, y); else red.lineTo (x, y);
    }
    g.setColour (text);
    g.strokePath (red, juce::PathStrokeType (1.4f));
    g.restoreState();

    for (int b = 0; b < 5; ++b)
    {
        const auto c = markerPosition (b);
        const bool active = dragging == b;
        g.setColour (active ? copper : panelRaised);
        g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
        g.setColour (copper);
        g.drawEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, 1.4f);
        g.setColour (active ? background : text);
        g.setFont (juce::Font (10.5f, juce::Font::bold));
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (16.0f, 16.0f).withCentre (c), juce::Justification::centred, false);
    }

    // legend, one row
    float x = r.getX() + 10.0f;
    g.setFont (juce::Font (11.0f));
    const std::pair<const char*, juce::Colour> legend[] = { { "dn.in", textDim }, { "dn.out", sage }, { "dn.removed", copper },
                                                            { "dn.line", meterMid }, { "dn.maxred", text } };
    for (const auto& item : legend)
    {
        const auto label = tr (item.first);
        const float w = (float) g.getCurrentFont().getStringWidth (label) + 4.0f;
        g.setColour (item.second);
        g.fillEllipse (x, r.getY() + 7.0f, 7.0f, 7.0f);
        g.setColour (text);
        g.drawText (label, juce::Rectangle<float> (x + 12.0f, r.getY() + 3.0f, w, 15.0f), juce::Justification::centredLeft, false);
        x += w + 28.0f;
    }

    // second row: hint on the left, values under the mouse on the right
    g.setFont (juce::Font (11.0f));
    g.setColour (meterMid);
    if (settings.mode < 0.5)
        g.drawText (tr ("dn.simple"), juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 20.0f, r.getWidth() * 0.5f, 15.0f),
                    juce::Justification::centredLeft, false);
    if (hovering)
    {
        const int p = juce::jlimit (0, kPoints - 1, (int) std::lround (std::log (hoverHz / kGraphLo) / std::log (kGraphHi / kGraphLo) * (kPoints - 1)));
        g.setColour (text);
        const auto s = freqText (hoverHz) + "   " + tr ("dn.r.in") + " " + dbText (input[(size_t) p]) + "   " + tr ("dn.r.out") + " "
                       + dbText (output[(size_t) p]) + "   " + tr ("dn.r.line") + " " + dbText (line[(size_t) p]) + "   "
                       + tr ("dn.r.red") + " " + juce::String (-reduction[(size_t) p], 1) + " dB";
        g.drawText (s, juce::Rectangle<float> (r.getRight() - 440.0f, r.getY() + 20.0f, 430.0f, 15.0f), juce::Justification::centredRight, false);
    }
    if (source == 0 && settings.mode > 0.5)
    {
        g.setFont (juce::Font (14.0f, juce::Font::bold));
        const auto label = tr ("dn.nosource");
        const float w = (float) g.getCurrentFont().getStringWidth (label) + 28.0f;
        const auto box = juce::Rectangle<float> (w, 26.0f).withCentre ({ r.getCentreX(), levelToY (-100.0) });
        g.setColour (panelRaised);
        g.fillRoundedRectangle (box, 6.0f);
        g.setColour (meterMid);
        g.drawRoundedRectangle (box, 6.0f, 1.2f);
        g.drawText (label, box, juce::Justification::centred, false);
    }
}

void BroadbandNoiseReducerGraph::mouseDown (const juce::MouseEvent& e)
{
    const int b = markerAt (e.position);
    if (b < 0)
        return;
    endDrag();
    dragging = b;
    for (const char* id : { ids::bandFreq[b], ids::bandReduction[b] })
        if (auto* prm = proc.getState().getParameter (id))
            prm->beginChangeGesture();
    repaint();
}

void BroadbandNoiseReducerGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;
    const int b = dragging;
    const double f = juce::jlimit (20.0, 20000.0, xToFreq (e.position.x));
    Settings s = proc.readSettings();
    s.bandFreq[b] = f;
    const double wanted = yToReduction (e.position.y);
    const double bandRed = juce::jlimit (-12.0, 12.0, s.bandRed[b] + (wanted - shapeAt (s, f).redDb));
    if (auto* prm = proc.getState().getParameter (ids::bandFreq[b]))
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) f));
    if (auto* prm = proc.getState().getParameter (ids::bandReduction[b]))
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) bandRed));
    hoverHz = f;
    hovering = true;
    refresh();
}

void BroadbandNoiseReducerGraph::endDrag()
{
    if (dragging >= 0)
        for (const char* id : { ids::bandFreq[dragging], ids::bandReduction[dragging] })
            if (auto* prm = proc.getState().getParameter (id))
                prm->endChangeGesture();
    dragging = -1;
}

void BroadbandNoiseReducerGraph::mouseUp (const juce::MouseEvent&)
{
    endDrag();
    repaint();
}

void BroadbandNoiseReducerGraph::mouseMove (const juce::MouseEvent& e)
{
    hovering = plot().contains (e.position);
    hoverHz = xToFreq (e.position.x);
    setMouseCursor (markerAt (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void BroadbandNoiseReducerGraph::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
    repaint();
}

void BroadbandNoiseReducerGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = markerAt (e.position);
    if (b < 0)
        return;
    for (const char* id : { ids::bandFreq[b], ids::bandThreshold[b], ids::bandReduction[b] })
        if (auto* prm = proc.getState().getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getDefaultValue());
            prm->endChangeGesture();
        }
    refresh();
}
} // namespace ofx::broadbandnoisereducer
