#include "HeadphonesSpeakerSimView.h"

#include "HeadphonesSpeakerSimIds.h"

#include <ofx/core/Translations.h>
#include <ofx/gui/Theme.h>

#include <cmath>

namespace ofx::headphonesspeakersim
{
using namespace gui::theme;

namespace
{
    constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
    constexpr float kGrabRadius = 26.0f;
}

HeadphonesSpeakerSimView::HeadphonesSpeakerSimView (juce::AudioProcessorValueTreeState& state, juce::Colour a)
    : pAngle (state.getParameter (ids::angle)),
      pDistance (state.getParameter (ids::distance)),
      pRoom (state.getParameter (ids::room)),
      pHead (state.getParameter (ids::headSize)),
      accent (a)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (30);
}

HeadphonesSpeakerSimView::~HeadphonesSpeakerSimView()
{
    stopTimer();
}

double HeadphonesSpeakerSimView::get (juce::RangedAudioParameter* p) const
{
    return (double) p->convertFrom0to1 (p->getValue());
}

void HeadphonesSpeakerSimView::set (juce::RangedAudioParameter* p, double realValue)
{
    p->setValueNotifyingHost (p->convertTo0to1 ((float) realValue));
}

void HeadphonesSpeakerSimView::timerCallback()
{
    const double a = get (pAngle), d = get (pDistance), r = get (pRoom), h = get (pHead);
    if (a != lastAngle || d != lastDistance || r != lastRoom || h != lastHead)
    {
        lastAngle = a;
        lastDistance = d;
        lastRoom = r;
        lastHead = h;
        repaint();
    }
}

HeadphonesSpeakerSimView::Layout HeadphonesSpeakerSimView::layoutFor (int width, int height) noexcept
{
    Layout l;
    l.cx = 0.5f * (float) width;
    l.cy = (float) height - 50.0f;
    const float byHeight = (l.cy - 32.0f) / 4.0f;
    const float byWidth = (0.5f * (float) width - 20.0f) / (4.0f * 0.7071f);
    l.pixelsPerMetre = std::min (byHeight, byWidth);
    return l;
}

juce::Point<float> HeadphonesSpeakerSimView::speakerPosition (const Layout& l, double angleDeg, double distance, bool left) noexcept
{
    const double theta = 0.5 * angleDeg * kDegToRad;
    const float dx = (float) (distance * std::sin (theta)) * l.pixelsPerMetre;
    const float dy = (float) (distance * std::cos (theta)) * l.pixelsPerMetre;
    return { l.cx + (left ? -dx : dx), l.cy - dy };
}

void HeadphonesSpeakerSimView::anglesFromPoint (const Layout& l, juce::Point<float> p, double& angleDeg, double& distance) noexcept
{
    const double dx = (double) std::abs (p.x - l.cx);
    const double dy = (double) (l.cy - p.y);
    const double theta = std::atan2 (dx, std::max (1.0, dy)) / kDegToRad; // 0..90 from straight ahead
    angleDeg = std::clamp (2.0 * theta, 20.0, 90.0);
    distance = std::clamp (std::sqrt (dx * dx + dy * dy) / (double) l.pixelsPerMetre, 0.5, 4.0);
}

void HeadphonesSpeakerSimView::mouseDown (const juce::MouseEvent& e)
{
    const auto l = layoutFor (getWidth(), getHeight());
    const double a = get (pAngle), d = get (pDistance);
    const auto pos = e.position;
    dragging = pos.getDistanceFrom (speakerPosition (l, a, d, true)) <= kGrabRadius
               || pos.getDistanceFrom (speakerPosition (l, a, d, false)) <= kGrabRadius;
    if (dragging)
    {
        pAngle->beginChangeGesture();
        pDistance->beginChangeGesture();
    }
}

void HeadphonesSpeakerSimView::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    double a = 60.0, d = 1.5;
    anglesFromPoint (layoutFor (getWidth(), getHeight()), e.position, a, d);
    set (pAngle, a);
    set (pDistance, d);
}

void HeadphonesSpeakerSimView::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
    {
        pAngle->endChangeGesture();
        pDistance->endChangeGesture();
        dragging = false;
    }
}

void HeadphonesSpeakerSimView::mouseDoubleClick (const juce::MouseEvent&)
{
    pAngle->beginChangeGesture();
    pDistance->beginChangeGesture();
    pAngle->setValueNotifyingHost (pAngle->getDefaultValue());
    pDistance->setValueNotifyingHost (pDistance->getDefaultValue());
    pAngle->endChangeGesture();
    pDistance->endChangeGesture();
}

void HeadphonesSpeakerSimView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (bounds, 5.0f);

    const double angle = get (pAngle), dist = get (pDistance), room = get (pRoom) * 0.01, head = get (pHead);
    const auto l = layoutFor (getWidth(), getHeight());

    // room outline, fading in with Room
    {
        const auto outline = bounds.reduced (7.0f);
        g.setColour (accent.withAlpha ((float) (0.06 + 0.62 * room)));
        g.drawRoundedRectangle (outline, 8.0f, 1.5f);
        if (room > 0.02)
        {
            g.setColour (accent.withAlpha ((float) (0.04 + 0.10 * room)));
            g.fillRoundedRectangle (outline, 8.0f);
        }
    }

    // distance rings
    g.setFont (juce::Font (9.0f));
    for (int m = 1; m <= 4; ++m)
    {
        const float r = (float) m * l.pixelsPerMetre;
        juce::Path ring;
        ring.addCentredArc (l.cx, l.cy, r, r, 0.0f, -juce::MathConstants<float>::halfPi * 1.0f,
                            juce::MathConstants<float>::halfPi * 1.0f, true);
        g.setColour (border);
        g.strokePath (ring, juce::PathStrokeType (1.0f));
        g.setColour (textDim.withAlpha (0.7f));
        g.drawText (juce::String (m) + " m", juce::Rectangle<float> (l.cx + 3.0f, l.cy - r - 6.0f, 30.0f, 11.0f),
                    juce::Justification::centredLeft, false);
    }

    const auto left = speakerPosition (l, angle, dist, true);
    const auto right = speakerPosition (l, angle, dist, false);

    // sight lines and angle arc
    {
        g.setColour (accent.withAlpha (0.35f));
        const float dashes[] = { 4.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (l.cx, l.cy, left.x, left.y), dashes, 2, 1.0f);
        g.drawDashedLine (juce::Line<float> (l.cx, l.cy, right.x, right.y), dashes, 2, 1.0f);
        const float theta = (float) (0.5 * angle * kDegToRad);
        juce::Path arc;
        arc.addCentredArc (l.cx, l.cy, 30.0f, 30.0f, 0.0f, -theta, theta, true);
        g.setColour (accent.withAlpha (0.8f));
        g.strokePath (arc, juce::PathStrokeType (1.5f));
    }

    // listener: head, nose, ears
    {
        const float hr = 12.0f * (float) (head / 8.75);
        g.setColour (textDim);
        juce::Path nose;
        nose.addTriangle (l.cx - 4.0f, l.cy - hr + 1.0f, l.cx + 4.0f, l.cy - hr + 1.0f, l.cx, l.cy - hr - 6.0f);
        g.fillPath (nose);
        g.setColour (panel);
        g.fillEllipse (l.cx - hr, l.cy - hr, 2.0f * hr, 2.0f * hr);
        g.setColour (text);
        g.drawEllipse (l.cx - hr, l.cy - hr, 2.0f * hr, 2.0f * hr, 1.5f);
        g.setColour (accent);
        g.fillRoundedRectangle (l.cx - hr - 4.0f, l.cy - 5.0f, 5.0f, 10.0f, 2.0f);
        g.fillRoundedRectangle (l.cx + hr - 1.0f, l.cy - 5.0f, 5.0f, 10.0f, 2.0f);
    }

    // speakers, turned towards the listener
    for (int side = 0; side < 2; ++side)
    {
        const auto p = side == 0 ? left : right;
        const float rot = std::atan2 (l.cx - p.x, p.y - l.cy); // box "up" points away from the listener
        juce::Path box;
        box.addRoundedRectangle (-10.0f, -13.0f, 20.0f, 26.0f, 3.0f);
        const auto t = juce::AffineTransform::rotation (juce::MathConstants<float>::pi - rot).translated (p.x, p.y);
        g.setColour (dragging ? accent.brighter (0.3f) : accent);
        g.fillPath (box, t);
        g.setColour (background);
        juce::Path cone;
        cone.addEllipse (-5.0f, -2.0f, 10.0f, 10.0f);
        g.fillPath (cone, t);
        g.setColour (text);
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        const float ly = p.y < 40.0f ? p.y + 22.0f : p.y - 24.0f;
        g.drawText (ofx::tr (side == 0 ? "hp.left" : "hp.right"),
                    juce::Rectangle<float> (p.x - 10.0f, ly - 6.0f, 20.0f, 12.0f), juce::Justification::centred, false);
    }

    // numeric read-out and hint
    g.setColour (text);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (juce::String (angle, 0) + juce::String::fromUTF8 ("\xc2\xb0") + "   " + juce::String (dist, 2) + " m",
                getLocalBounds().reduced (14, 10).removeFromTop (16), juce::Justification::centredLeft, false);
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f));
    g.drawText (ofx::tr ("hp.hint"), getLocalBounds().reduced (14, 10).removeFromBottom (14),
                juce::Justification::centredLeft, false);
}

void HeadphonesSpeakerSimBanner::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (accent.withAlpha (0.14f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (accent.withAlpha (0.7f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setColour (text);
    g.setFont (juce::Font (11.5f, juce::Font::bold));
    g.drawText (ofx::tr ("hp.banner"), getLocalBounds().reduced (12, 0), juce::Justification::centredLeft, true);
}
} // namespace ofx::headphonesspeakersim
