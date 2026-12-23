#include <ofx/gui/EqCurveView.h>

namespace ofx::gui
{
using namespace theme;

EqCurveView::EqCurveView()
{
    backdrop.setDbRange (minDb, maxDb);
    addAndMakeVisible (backdrop);
    setWantsKeyboardFocus (false);
}

void EqCurveView::resized()
{
    backdrop.setBounds (getLocalBounds());
}

void EqCurveView::setSampleRate (double fs)
{
    sampleRate = fs;
    repaint();
}

void EqCurveView::setDbRange (float lo, float hi)
{
    minDb = lo;
    maxDb = hi;
    backdrop.setDbRange (lo, hi);
    repaint();
}

void EqCurveView::setFrequencyRange (double lo, double hi)
{
    backdrop.setFrequencyRange (lo, hi);
    repaint();
}

void EqCurveView::setBands (const std::vector<EqBand>& newBands)
{
    bands = newBands;
    if (selected >= (int) bands.size())
        selected = -1;
    repaint();
}

void EqCurveView::setSelectedBand (int index)
{
    selected = index < (int) bands.size() ? index : -1;
    repaint();
}

double EqCurveView::bandResponseDb (const EqBand& b, double fs, double hz)
{
    const auto coeffs = ofx::dsp::makeBiquadCoeffs (b.type, fs, b.frequency, b.q, b.hasGain() ? (double) b.gainDb : 0.0);
    const double mag = ofx::dsp::biquadMagnitude (coeffs, fs, hz);
    return ofx::dsp::gainToDb (mag) * juce::jmax (1, b.slopeStages);
}

double EqCurveView::totalResponseDb (double hz) const
{
    double db = 0.0;
    for (const auto& b : bands)
        if (b.enabled)
            db += bandResponseDb (b, sampleRate, hz);
    return db;
}

juce::Point<float> EqCurveView::getNodePosition (int i) const
{
    const auto& b = bands[(size_t) i];
    const float y = b.hasGain() ? backdrop.dbToY (b.gainDb) : backdrop.dbToY (0.0f);
    return { backdrop.frequencyToX (b.frequency), y };
}

int EqCurveView::hitTestBand (juce::Point<float> p, float radius) const
{
    int best = -1;
    float bestDistance = radius;
    for (int i = (int) bands.size(); --i >= 0;)
    {
        const float d = getNodePosition (i).getDistanceFrom (p);
        if (d <= bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

void EqCurveView::dragBandTo (int i, juce::Point<float> p)
{
    if (i < 0 || i >= (int) bands.size())
        return;
    auto& b = bands[(size_t) i];
    b.frequency = (float) juce::jlimit (10.0, 0.49 * sampleRate, backdrop.xToFrequency (p.x));
    if (b.hasGain())
        b.gainDb = juce::jlimit (minDb, maxDb, backdrop.yToDb (p.y));
    repaint();
    if (onBandChanged)
        onBandChanged (i, b);
}

void EqCurveView::mouseDown (const juce::MouseEvent& e)
{
    const int hit = hitTestBand (e.position);
    if (hit != selected)
    {
        selected = hit;
        if (onBandSelected)
            onBandSelected (hit);
        repaint();
    }
    dragging = hit;
    if (hit >= 0 && onGesture)
        onGesture (hit, true);
}

void EqCurveView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging >= 0)
        dragBandTo (dragging, e.position);
}

void EqCurveView::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0 && onGesture)
        onGesture (dragging, false);
    dragging = -1;
}

void EqCurveView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int hit = hitTestBand (e.position);
    if (hit >= 0 && onBandDoubleClicked)
        onBandDoubleClicked (hit);
}

void EqCurveView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int hit = hitTestBand (e.position, 16.0f);
    const int index = hit >= 0 ? hit : selected;
    if (index < 0 || index >= (int) bands.size())
        return;
    auto& b = bands[(size_t) index];
    b.q = juce::jlimit (0.1f, 18.0f, b.q * std::pow (1.25f, wheel.deltaY * (wheel.isReversed ? -4.0f : 4.0f)));
    repaint();
    if (onBandChanged)
        onBandChanged (index, b);
}

void EqCurveView::paintOverChildren (juce::Graphics& g)
{
    const auto area = backdrop.getPlotArea();
    if (area.getWidth() < 4.0f)
        return;

    g.saveState();
    g.reduceClipRegion (area.toNearestInt());

    const float zeroY = backdrop.dbToY (0.0f);
    juce::Path curve;
    for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
    {
        const double hz = backdrop.xToFrequency (x);
        const float y = juce::jlimit (area.getY(), area.getBottom(), backdrop.dbToY ((float) totalResponseDb (hz)));
        if (x == area.getX())
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }
    juce::Path fill (curve);
    fill.lineTo (area.getRight(), zeroY);
    fill.lineTo (area.getX(), zeroY);
    fill.closeSubPath();
    const auto accent = bands.empty() ? copper : bands.front().colour;
    g.setColour (accent.withAlpha (0.18f));
    g.fillPath (fill);
    g.setColour (accent);
    g.strokePath (curve, juce::PathStrokeType (1.8f));
    g.restoreState();

    g.setFont (juce::Font (9.0f, juce::Font::bold));
    for (int i = 0; i < (int) bands.size(); ++i)
    {
        const auto& b = bands[(size_t) i];
        const auto p = getNodePosition (i);
        const float r = i == selected ? 8.0f : 6.5f;
        g.setColour (b.enabled ? b.colour : textDim.withAlpha (0.5f));
        g.fillEllipse (p.x - r, p.y - r, 2 * r, 2 * r);
        g.setColour (i == selected ? text : background);
        g.drawEllipse (p.x - r, p.y - r, 2 * r, 2 * r, 1.5f);
        g.setColour (background);
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - r, p.y - r, 2 * r, 2 * r), juce::Justification::centred, false);
    }
}
} // namespace ofx::gui
