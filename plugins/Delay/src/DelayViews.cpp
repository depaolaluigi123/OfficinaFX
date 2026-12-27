#include "DelayViews.h"

#include "DelayCommon.h"
#include "DelayIds.h"

#include <ofx/gui/Theme.h>

namespace ofx::delay
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff5aa9c9 };
    const juce::Colour kSecond { 0xffd9844a };

    double readParam (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        if (auto* v = s.getRawParameterValue (id))
            return (double) v->load();
        return 0.0;
    }

    double timeFor (juce::AudioProcessorValueTreeState& s, const juce::String& timeId, const juce::String& syncId)
    {
        const int sync = (int) readParam (s, syncId);
        if (sync > 0)
            return util::syncBeats (sync) * 500.0; // 120 BPM
        return readParam (s, timeId);
    }
} // namespace

// ------------------------------------------------------------------------------------------ EchoView
EchoView::EchoView (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

void EchoView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 5.0f);
    r = r.reduced (12.0f, 14.0f);

    const double t = timeFor (apvts, ids::time, ids::sync);
    const double fb = std::min (1.0, readParam (apvts, ids::feedback) * 0.01);
    const bool pingPong = (int) readParam (apvts, ids::engine) == kPingPong;
    const double tr = pingPong ? t * readParam (apvts, ids::offset) : t;

    // collect the repeats until they are inaudible or beyond the display range
    struct Echo
    {
        double pos, level;
        int channel;
    };
    std::vector<Echo> echoes;
    double pos = 0.0, level = 1.0;
    for (int n = 0; n < 40 && level > 0.015; ++n)
    {
        const int channel = pingPong ? n % 2 : 0;
        pos += (pingPong && n % 2 == 1) ? tr : t;
        echoes.push_back ({ pos, level, channel });
        level *= std::max (0.0, fb);
        if (fb < 0.02)
            break;
    }
    const double range = std::max (500.0, echoes.empty() ? 500.0 : echoes.back().pos * 1.05);
    const double rangeClamped = std::min (range, 16000.0);

    g.setColour (border);
    g.drawHorizontalLine ((int) r.getBottom(), r.getX(), r.getRight());
    // the input impulse
    g.setColour (textDim);
    g.fillRect (juce::Rectangle<float> (r.getX() - 1.0f, r.getY(), 3.0f, r.getHeight()));

    const bool backwards = readParam (apvts, ids::reverse) > 0.5;
    for (auto& e : echoes)
    {
        if (e.pos > rangeClamped)
            break;
        const float x = r.getX() + (float) (e.pos / rangeClamped) * r.getWidth();
        const float h = (float) e.level * r.getHeight();
        g.setColour ((e.channel == 0 ? kAccent : kSecond).withAlpha (0.9f));
        if (backwards) // a repeat played backwards swells up to its end
        {
            const float w = (float) (0.8 * std::min (t, tr) / rangeClamped) * r.getWidth();
            juce::Path wedge;
            wedge.addTriangle (x - w, r.getBottom(), x + 2.0f, r.getBottom() - h, x + 2.0f, r.getBottom());
            g.fillPath (wedge);
        }
        else
            g.fillRoundedRectangle (x - 2.0f, r.getBottom() - h, 4.0f, h, 1.5f);
    }
}

// ------------------------------------------------------------------------------------------ TapTimeline
TapTimeline::TapTimeline (juce::AudioProcessorValueTreeState& state) : apvts (state) {}

double TapTimeline::tapTimeMs (int tap) const
{
    if (tap >= kNumTaps)
        return timeFor (apvts, ids::fbTapTime, ids::fbTapSync);
    return timeFor (apvts, ids::tapTime (tap + 1), ids::tapSync (tap + 1));
}

double TapTimeline::getDisplayRangeMs() const
{
    double m = 500.0;
    for (int t = 0; t <= kNumTaps; ++t)
        m = std::max (m, tapTimeMs (t));
    return std::min (4000.0, m * 1.1);
}

float TapTimeline::xForTime (double ms) const
{
    return 10.0f + (float) (ms / getDisplayRangeMs()) * ((float) getWidth() - 20.0f);
}

void TapTimeline::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 5.0f);

    const double range = getDisplayRangeMs();
    g.setColour (border);
    const double step = range > 2000.0 ? 500.0 : range > 800.0 ? 200.0 : 100.0;
    for (double t = step; t < range; t += step)
        g.drawVerticalLine ((int) xForTime (t), 6.0f, r.getHeight() - 6.0f);

    for (int t = kNumTaps; t >= 0; --t)
    {
        const bool fbTap = t == kNumTaps;
        const bool on = fbTap ? readParam (apvts, ids::fbTapGain) > -59.9 : readParam (apvts, ids::tapOn (t + 1)) > 0.5;
        const double gainDb = fbTap ? readParam (apvts, ids::fbTapGain) : readParam (apvts, ids::tapGain (t + 1));
        const float h = (float) juce::jlimit (0.04, 1.0, 1.0 + gainDb / 60.0) * (r.getHeight() - 22.0f);
        const float x = xForTime (tapTimeMs (t));
        const auto colour = fbTap ? sage : kAccent;
        g.setColour (colour.withAlpha (on ? 0.95f : 0.25f));
        g.fillRoundedRectangle (x - 3.0f, r.getBottom() - 8.0f - h, 6.0f, h, 2.0f);
        g.setColour (text.withAlpha (on ? 1.0f : 0.4f));
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.drawText (fbTap ? "FB" : juce::String (t + 1), (int) x - 10, (int) (r.getBottom() - 8.0f - h) - 14, 20, 12,
                    juce::Justification::centred, false);
    }
}

int TapTimeline::tapAt (juce::Point<float> p) const
{
    int best = -1;
    float bestDist = 12.0f;
    for (int t = 0; t <= kNumTaps; ++t)
    {
        const float d = std::abs (p.x - xForTime (tapTimeMs (t)));
        if (d < bestDist)
        {
            bestDist = d;
            best = t;
        }
    }
    return best;
}

void TapTimeline::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
}

void TapTimeline::mouseDown (const juce::MouseEvent& e)
{
    dragged = tapAt (e.position);
    if (dragged < 0)
        return;
    const auto timeId = dragged >= kNumTaps ? juce::String (ids::fbTapTime) : juce::String (ids::tapTime (dragged + 1));
    const auto gainId = dragged >= kNumTaps ? juce::String (ids::fbTapGain) : juce::String (ids::tapGain (dragged + 1));
    for (const auto& id : { timeId, gainId })
        if (auto* p = apvts.getParameter (id))
            p->beginChangeGesture();
    mouseDrag (e);
}

void TapTimeline::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged < 0)
        return;
    const bool fbTap = dragged >= kNumTaps;
    const int sync = (int) readParam (apvts, fbTap ? juce::String (ids::fbTapSync) : juce::String (ids::tapSync (dragged + 1)));
    if (sync == 0)
    {
        const double ms = (e.position.x - 10.0) / ((double) getWidth() - 20.0) * getDisplayRangeMs();
        setParam (fbTap ? juce::String (ids::fbTapTime) : juce::String (ids::tapTime (dragged + 1)),
                  (float) juce::jlimit (1.0, 4000.0, ms));
    }
    const float frac = juce::jlimit (0.0f, 1.0f, (((float) getHeight() - 8.0f) - e.position.y) / ((float) getHeight() - 22.0f));
    setParam (fbTap ? juce::String (ids::fbTapGain) : juce::String (ids::tapGain (dragged + 1)),
              juce::jlimit (-60.0f, 0.0f, (frac - 1.0f) * 60.0f));
    repaint();
}

void TapTimeline::mouseUp (const juce::MouseEvent&)
{
    if (dragged < 0)
        return;
    const auto timeId = dragged >= kNumTaps ? juce::String (ids::fbTapTime) : juce::String (ids::tapTime (dragged + 1));
    const auto gainId = dragged >= kNumTaps ? juce::String (ids::fbTapGain) : juce::String (ids::tapGain (dragged + 1));
    for (const auto& id : { timeId, gainId })
        if (auto* p = apvts.getParameter (id))
            p->endChangeGesture();
    dragged = -1;
}
} // namespace ofx::delay
