#include "MovingSoundSourceViews.h"

#include "MovingSoundSourceIds.h"

namespace ofx::movingsoundsource
{
namespace
{
    const char* const kHandleIds[2][2] = { { ids::startX, ids::startY }, { ids::endX, ids::endY } };
}

PathView::PathView (MovingSoundSourceProcessor& p, juce::Colour accentColour) : proc (p), accent (accentColour) {}

juce::Point<float> PathView::toPixel (double x, double y) const
{
    const auto a = area();
    const float half = 0.5f * std::min (a.getWidth(), a.getHeight());
    return { a.getCentreX() + (float) x * half / kRange, a.getCentreY() - (float) y * half / kRange };
}

juce::Point<float> PathView::toWorld (juce::Point<float> px) const
{
    const auto a = area();
    const float half = 0.5f * std::min (a.getWidth(), a.getHeight());
    return { (px.x - a.getCentreX()) * kRange / half, (a.getCentreY() - px.y) * kRange / half };
}

void PathView::setParam (const char* id, float v)
{
    if (auto* prm = proc.getState().getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (-1.0f, 1.0f, v)));
}

void PathView::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto a = area();
    g.setColour (panelRaised.darker (0.3f));
    g.fillRoundedRectangle (a, 4.0f);
    g.setColour (border);
    g.drawRoundedRectangle (a, 4.0f, 1.0f);

    g.saveState();
    g.reduceClipRegion (a.toNearestInt());
    const auto c = toPixel (0.0, 0.0);
    g.setColour (border);
    g.drawHorizontalLine ((int) c.y, a.getX(), a.getRight());
    g.drawVerticalLine ((int) c.x, a.getY(), a.getBottom());
    for (float rad : { 0.5f, 1.0f })
    {
        const float rp = toPixel (rad, 0.0).x - c.x;
        g.drawEllipse (c.x - rp, c.y - rp, 2.0f * rp, 2.0f * rp, 1.0f);
    }

    util::Path path;
    path.sx = get (ids::startX);
    path.sy = get (ids::startY);
    path.ex = get (ids::endX);
    path.ey = get (ids::endY);
    path.bend = get (ids::bend);

    juce::Path line;
    for (int i = 0; i <= 64; ++i)
    {
        double x, y;
        path.at (i / 64.0, x, y);
        const auto px = toPixel (x, y);
        i == 0 ? line.startNewSubPath (px) : line.lineTo (px);
    }
    g.setColour (accent.withAlpha (0.8f));
    g.strokePath (line, juce::PathStrokeType (2.0f));

    double cx, cy;
    path.at (path.closestU(), cx, cy);
    const auto cp = toPixel (cx, cy);
    g.setColour (textDim);
    g.drawLine (cp.x - 4, cp.y, cp.x + 4, cp.y);
    g.drawLine (cp.x, cp.y - 4, cp.x, cp.y + 4);

    // listener
    g.setColour (text);
    g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
    g.setColour (panel);
    g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);

    // handles
    const auto sp = toPixel (path.sx, path.sy), ep = toPixel (path.ex, path.ey);
    g.setColour (accent);
    g.drawEllipse (sp.x - 6.0f, sp.y - 6.0f, 12.0f, 12.0f, 2.0f);
    g.fillEllipse (ep.x - 6.0f, ep.y - 6.0f, 12.0f, 12.0f);

    // moving source
    const auto dp = toPixel (proc.getDotX(), proc.getDotY());
    g.setColour (copper.withAlpha (proc.isRunning() ? 1.0f : 0.55f));
    g.fillEllipse (dp.x - 7.0f, dp.y - 7.0f, 14.0f, 14.0f);
    g.setColour (text);
    g.drawEllipse (dp.x - 7.0f, dp.y - 7.0f, 14.0f, 14.0f, 1.0f);
    g.restoreState();
}

void PathView::mouseDown (const juce::MouseEvent& e)
{
    const double ps = (double) e.position.getDistanceFrom (toPixel (get (ids::startX), get (ids::startY)));
    const double pe = (double) e.position.getDistanceFrom (toPixel (get (ids::endX), get (ids::endY)));
    dragging = ps <= pe ? 0 : 1;
    for (const char* id : kHandleIds[dragging])
        if (auto* prm = proc.getState().getParameter (id))
            prm->beginChangeGesture();
    mouseDrag (e);
}

void PathView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;
    const auto w = toWorld (e.position);
    setParam (kHandleIds[dragging][0], w.x);
    setParam (kHandleIds[dragging][1], w.y);
    repaint();
}

void PathView::mouseUp (const juce::MouseEvent&)
{
    if (dragging < 0)
        return;
    for (const char* id : kHandleIds[dragging])
        if (auto* prm = proc.getState().getParameter (id))
            prm->endChangeGesture();
    dragging = -1;
}
} // namespace ofx::movingsoundsource
