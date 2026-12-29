#include "DelayViews.h"

#include "DelayCommon.h"
#include "DelayIds.h"
#include "DelayProcessor.h"

#include <ofx/gui/Theme.h>
#include <ofx/gui/UiKit.h>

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
    const bool diffuse = (int) readParam (apvts, ids::engine) == kDiffuse;
    const double amount = diffuse ? readParam (apvts, ids::diffusion) * 0.01 : 0.0;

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

    const bool backwards = readParam (apvts, ids::reverse) > 0.5 && ! diffuse;
    int repeat = 0;
    for (auto& e : echoes)
    {
        ++repeat;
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
        else if (amount > 0.0) // every pass through the diffusers smears the repeat a little more
        {
            const float spread = 4.0f + (float) (amount * repeat) * 14.0f;
            g.setColour (kAccent.withAlpha ((float) (0.9 / (1.0 + 0.6 * amount * repeat))));
            juce::Path hill;
            hill.startNewSubPath (x - spread, r.getBottom());
            hill.quadraticTo (x, r.getBottom() - 2.0f * h, x + spread, r.getBottom());
            hill.closeSubPath();
            g.fillPath (hill);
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
// ------------------------------------------------------------------------------------------ MachineView
namespace
{
    constexpr float kTurn = juce::MathConstants<float>::twoPi;

    juce::String formatTime (double ms)
    {
        return (ms < 100.0 ? juce::String (ms, 1) : juce::String (juce::roundToInt (ms))) + " ms";
    }

    void label (juce::Graphics& g, juce::Point<float> centre, const juce::String& top, const juce::String& bottom,
                bool lit)
    {
        auto r = juce::Rectangle<float> (90.0f, 28.0f).withCentre (centre);
        g.setColour (lit ? text : textDim);
        g.setFont (juce::Font (12.0f, juce::Font::bold));
        g.drawText (top, r.removeFromTop (bottom.isEmpty() ? 28.0f : 14.0f), juce::Justification::centred, false);
        g.setFont (juce::Font (11.0f));
        g.setColour (textDim);
        g.drawText (bottom, r, juce::Justification::centred, false);
    }

    /** A wheel with spokes, turned by `angle`. */
    void wheel (juce::Graphics& g, juce::Point<float> c, float radius, float angle, int spokes)
    {
        g.setColour (panelRaised);
        g.fillEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius);
        g.setColour (textDim.withAlpha (0.8f));
        g.drawEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, 1.5f);
        for (int k = 0; k < spokes; ++k)
        {
            const float a = angle + kTurn * (float) k / (float) spokes;
            g.drawLine (juce::Line<float> (uikit::onCircle (c, radius * 0.22f, a), uikit::onCircle (c, radius * 0.82f, a)),
                        radius > 30.0f ? 5.0f : 1.5f);
        }
        g.fillEllipse (c.x - radius * 0.18f, c.y - radius * 0.18f, radius * 0.36f, radius * 0.36f);
    }
} // namespace

MachineView::MachineView (DelayProcessor& processor) : proc (processor)
{
    setInterceptsMouseClicks (false, false);
}

float MachineView::levelAt (float age) const
{
    float at = proc.getMachinePhase() - age;
    at -= std::floor (at);
    return proc.getSurfaceLevel (juce::jlimit (0, kNumSurfaceSegments - 1, (int) (at * (float) kNumSurfaceSegments)));
}

bool MachineView::headOn (int head) const
{
    return readParam (proc.getState(), ids::headOn (head + 1)) > 0.5;
}

float MachineView::headVolume (int head) const
{
    return (float) (0.01 * readParam (proc.getState(), ids::headLevel (head + 1)));
}

void MachineView::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    auto& st = proc.getState();
    const int engine = (int) readParam (st, ids::engine);
    // the time of the last playback head
    const int record = (int) readParam (st, ids::drumRecord);
    const double time = lastHeadSpan (engine)
                        * machineTimeMs (engine, juce::jlimit (1.0, 4000.0, timeFor (st, ids::time, ids::sync)), record);
    if (engine == kDrumEcho)
        paintDrum (g, proc.getMachinePhase(), headsFor (engine), time);
    else if (engine == kOilCan)
        paintOilCan (g, proc.getMachinePhase(), headsFor (engine), time);
    else
        paintTape (g, proc.getMachinePhase(), headsFor (engine), time);
}

void MachineView::paintTape (juce::Graphics& g, float phase, int heads, double timeMs)
{
    const float w = (float) getWidth();
    constexpr float tapeY = 244.0f, recordX = 86.0f, lastX = 470.0f, reelY = 134.0f, reelR = 72.0f;
    const float eraseX = recordX - 46.0f, leftX = 88.0f, rightX = w - 88.0f;

    // reels, then the tape: left reel - guide - heads - guide - right reel
    wheel (g, { leftX, reelY }, reelR, phase * kTurn, 3);
    wheel (g, { rightX, reelY }, reelR, phase * kTurn, 3);
    const juce::Point<float> guideL (14.0f, tapeY - 10.0f), guideR (w - 14.0f, tapeY - 10.0f);
    juce::Path tape;
    tape.startNewSubPath (leftX - reelR * 0.9f, reelY + reelR * 0.45f);
    tape.lineTo (guideL.x, tapeY);
    tape.lineTo (guideR.x, tapeY);
    tape.lineTo (rightX + reelR * 0.9f, reelY + reelR * 0.45f);
    g.setColour (juce::Colour (0xff6b5040));
    g.strokePath (tape, juce::PathStrokeType (3.0f));
    wheel (g, guideL, 10.0f, phase * kTurn * 4.0f, 3);
    wheel (g, guideR, 10.0f, phase * kTurn * 4.0f, 3);

    // the recorded signal, between the record head in use and the last playback head
    const float span = lastX - recordX;
    const float step = span / ((float) kLastHeadPos * (float) kNumSurfaceSegments);
    for (int i = 0; i < kNumSurfaceSegments; ++i)
    {
        float age = phase - ((float) i + 0.5f) / (float) kNumSurfaceSegments;
        age -= std::floor (age);
        if (age > (float) kLastHeadPos)
            continue;
        const float level = juce::jmin (1.0f, std::sqrt (proc.getSurfaceLevel (i)));
        if (level < 0.02f)
            continue;
        const float x = recordX + span * age / (float) kLastHeadPos;
        const float height = 3.0f + 16.0f * level;
        g.setColour (kAccent.withAlpha (0.25f + 0.75f * level));
        g.fillRect (juce::Rectangle<float> (juce::jmin (step + 0.6f, lastX - x + 1.0f), height).withPosition (x, tapeY - height * 0.5f));
    }

    // capstan and pinch roller
    const float capstanX = lastX + 40.0f;
    wheel (g, { capstanX, tapeY - 6.0f }, 5.0f, phase * kTurn * 6.0f, 3);
    wheel (g, { capstanX, tapeY + 17.0f }, 16.0f, -phase * kTurn * 3.0f, 3);

    auto head = [&g] (float x, bool lit, float level, float volume = 1.0f)
    {
        level *= volume;
        const auto block = juce::Rectangle<float> (26.0f, 34.0f).withPosition (x - 13.0f, tapeY + 4.0f);
        if (lit && level > 0.02f)
        {
            g.setColour (kAccent.withAlpha (0.45f * juce::jmin (1.0f, level)));
            g.fillRoundedRectangle (block.expanded (7.0f), 9.0f);
        }
        g.setColour (lit ? border.interpolatedWith (kAccent, 0.25f + 0.75f * volume) : border);
        g.fillRoundedRectangle (block, 4.0f);
        g.setColour (juce::Colour (0xff101215));
        g.fillRect (juce::Rectangle<float> (3.0f, 9.0f).withCentre ({ x, block.getY() + 4.5f }));
    };
    head (eraseX, false, 0.0f);
    label (g, { eraseX, tapeY + 58.0f }, ofx::tr ("l.erase"), {}, false);
    const int record = (int) readParam (proc.getState(), ids::drumRecord);
    for (int r : { (int) kRecordLong, (int) kRecordShort })
    {
        const float turns = r == kRecordShort ? (float) kShortRecordPos : 0.0f, x = recordX + span * turns / (float) kLastHeadPos;
        head (x, r == record, std::sqrt (levelAt (turns)));
        label (g, { x, tapeY + 58.0f }, ofx::tr ("l.record"), ofx::tr (r == kRecordShort ? "choice.Short" : "choice.Long"), r == record);
    }
    for (int h = 0; h < heads; ++h)
    {
        const float share = (float) headShare (h, kRecordLong);
        const float x = recordX + span * share;
        head (x, headOn (h), std::sqrt (levelAt ((float) kLastHeadPos * share)), headVolume (h));
        label (g, { x, tapeY + 58.0f }, juce::String (h + 1), formatTime (timeMs * headShare (h, record)), headOn (h) && headVolume (h) > 0.0f);
    }

    // nominal speed: 30 cm from the long record head to the last playback head
    g.setColour (textDim);
    g.setFont (juce::Font (12.0f));
    g.drawText (ofx::tr ("l.tapeSpeed") + ": " + juce::String (30000.0 / timeMs, 1) + " cm/s",
                juce::Rectangle<float> (w * 0.5f - 150.0f, 20.0f, 300.0f, 18.0f), juce::Justification::centred, false);
}

void MachineView::paintDrum (juce::Graphics& g, float phase, int heads, double timeMs)
{
    const juce::Point<float> c ((float) getWidth() * 0.5f, (float) getHeight() * 0.5f + 4.0f);
    constexpr float radius = 102.0f;
    // just outside the heads, pushed away from them according to the side they are on
    auto labelAt = [c] (float turns)
    {
        const float a = turns * kTurn;
        return uikit::onCircle (c, radius + 34.0f, a) + juce::Point<float> (42.0f * std::sin (a), -14.0f * std::cos (a));
    };

    wheel (g, c, radius - 12.0f, phase * kTurn, 5);
    g.setColour (juce::Colour (0xff101215)); // hub mark
    const auto mark = uikit::onCircle (c, radius * 0.6f, phase * kTurn + 0.6f);
    g.fillEllipse (mark.x - 6.0f, mark.y - 6.0f, 12.0f, 12.0f);

    // magnetic rim: the long record head is at the top, the drum turns clockwise
    g.setColour (border);
    g.drawEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, 11.0f);
    const float half = kTurn * 0.5f / (float) kNumSurfaceSegments;
    for (int i = 0; i < kNumSurfaceSegments; ++i)
    {
        float age = phase - ((float) i + 0.5f) / (float) kNumSurfaceSegments;
        age -= std::floor (age);
        const float level = juce::jmin (1.0f, std::sqrt (proc.getSurfaceLevel (i)));
        if (age > (float) kErasePos || level < 0.02f)
            continue;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, radius, radius, 0.0f, age * kTurn - half, age * kTurn + half + 0.004f, true);
        g.setColour (kAccent.withAlpha (0.15f + 0.85f * level));
        g.strokePath (arc, juce::PathStrokeType (11.0f));
    }

    auto head = [&g, c] (float turns, bool lit, float level, float strength = 1.0f)
    {
        const float a = turns * kTurn;
        juce::Path block;
        block.addRoundedRectangle (c.x - 10.0f, c.y - radius - 27.0f, 20.0f, 20.0f, 4.0f);
        block.addRectangle (c.x - 2.0f, c.y - radius - 8.0f, 4.0f, 4.0f);
        block.applyTransform (juce::AffineTransform::rotation (a, c.x, c.y));
        if (lit && level > 0.02f)
        {
            const auto p = uikit::onCircle (c, radius + 17.0f, a);
            g.setColour (kAccent.withAlpha (0.45f * strength * juce::jmin (1.0f, level)));
            g.fillEllipse (p.x - 19.0f, p.y - 19.0f, 38.0f, 38.0f);
        }
        g.setColour (lit ? border.interpolatedWith (kAccent, 0.2f + 0.8f * strength) : border);
        g.fillPath (block);
    };
    head ((float) kErasePos, false, 0.0f);
    label (g, labelAt ((float) kErasePos), ofx::tr ("l.erase"), {}, false);
    const int record = (int) readParam (proc.getState(), ids::drumRecord);
    for (int r : { (int) kRecordLong, (int) kRecordShort })
    {
        const float turns = r == kRecordShort ? (float) kShortRecordPos : 0.0f;
        head (turns, r == record, std::sqrt (levelAt (turns)));
        label (g, labelAt (turns), ofx::tr (r == kRecordShort ? "l.recShort" : "l.recLong"), {}, r == record);
    }
    for (int h = 0; h < heads; ++h)
    {
        const float turns = (float) (kLastHeadPos * headShare (h, kRecordLong));
        head (turns, headOn (h), std::sqrt (levelAt (turns)), headVolume (h));
        label (g, labelAt (turns), juce::String (h + 1), formatTime (timeMs * headShare (h, record)),
               headOn (h) && headVolume (h) > 0.0f);
    }

    // one turn takes 4/3 of the delay time
    g.setColour (textDim);
    g.setFont (juce::Font (12.0f));
    g.drawText (ofx::tr ("l.drumSpeed") + ": " + juce::String (juce::roundToInt (60000.0 * kLastHeadPos / timeMs)) + " rpm",
                juce::Rectangle<float> (16.0f, 16.0f, 260.0f, 18.0f), juce::Justification::centredLeft, false);
}

void MachineView::paintOilCan (juce::Graphics& g, float phase, int heads, double timeMs)
{
    const juce::Point<float> c ((float) getWidth() * 0.5f, (float) getHeight() * 0.5f + 4.0f);
    constexpr float radius = 102.0f;
    auto labelAt = [c] (float turns)
    {
        const float a = turns * kTurn;
        return uikit::onCircle (c, radius + 38.0f, a) + juce::Point<float> (42.0f * std::sin (a), -14.0f * std::cos (a));
    };

    // the can seen from above, the oil in it and its sheen
    const float can = radius + 16.0f;
    g.setColour (juce::Colour (0xff3a3f47));
    g.fillEllipse (c.x - can - 8.0f, c.y - can - 8.0f, 2.0f * can + 16.0f, 2.0f * can + 16.0f);
    g.setColour (juce::Colour (0xff1d1a14));
    g.fillEllipse (c.x - can, c.y - can, 2.0f * can, 2.0f * can);
    for (int k = 0; k < 3; ++k)
    {
        const float a = (phase + (float) k / 3.0f) * kTurn;
        const auto from = uikit::onCircle (c, can, a);
        juce::Path sheen;
        sheen.addCentredArc (c.x, c.y, can - 6.0f - 3.0f * (float) k, can - 6.0f - 3.0f * (float) k, 0.0f, a, a + 1.3f, true);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x00c9a45a), from.x, from.y, juce::Colour (0x66c9a45a),
                                                 uikit::onCircle (c, can, a + 1.3f).x, uikit::onCircle (c, can, a + 1.3f).y, false));
        g.strokePath (sheen, juce::PathStrokeType (8.0f));
    }

    wheel (g, c, radius - 14.0f, phase * kTurn, 4);
    g.setColour (border);
    g.drawEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, 11.0f);
    const float half = kTurn * 0.5f / (float) kNumSurfaceSegments;
    for (int i = 0; i < kNumSurfaceSegments; ++i)
    {
        float age = phase - ((float) i + 0.5f) / (float) kNumSurfaceSegments;
        age -= std::floor (age);
        // nothing erases the disc: past the last pickup the charge only fades
        const float fade = age <= (float) kLastHeadPos ? 1.0f
                                                       : 1.0f - 0.8f * (age - (float) kLastHeadPos) / (1.0f - (float) kLastHeadPos);
        const float level = juce::jmin (1.0f, std::sqrt (proc.getSurfaceLevel (i)));
        if (level < 0.02f)
            continue;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, radius, radius, 0.0f, age * kTurn - half, age * kTurn + half + 0.004f, true);
        g.setColour (kAccent.withAlpha ((0.15f + 0.85f * level) * fade));
        g.strokePath (arc, juce::PathStrokeType (11.0f));
    }

    auto wiper = [&g, c] (float turns, bool lit, float level)
    {
        const float a = turns * kTurn;
        const auto tip = uikit::onCircle (c, radius + 4.0f, a), pivot = uikit::onCircle (c, radius + 30.0f, a);
        if (lit && level > 0.02f)
        {
            g.setColour (kAccent.withAlpha (0.45f * juce::jmin (1.0f, level)));
            g.fillEllipse (tip.x - 14.0f, tip.y - 14.0f, 28.0f, 28.0f);
        }
        g.setColour (lit ? kAccent : border);
        g.drawLine (juce::Line<float> (pivot, tip), 5.0f);
        g.fillEllipse (pivot.x - 8.0f, pivot.y - 8.0f, 16.0f, 16.0f);
    };
    wiper (0.0f, true, std::sqrt (levelAt (0.0f)));
    label (g, labelAt (0.0f), ofx::tr ("l.record"), {}, true);
    for (int h = 0; h < heads; ++h)
    {
        const float share = (float) (h + 1) / (float) heads;
        const float turns = (float) kLastHeadPos * share;
        wiper (turns, headOn (h), std::sqrt (levelAt (turns)));
        label (g, labelAt (turns), juce::String (h + 1), formatTime (timeMs * share), headOn (h));
    }

    g.setColour (textDim);
    g.setFont (juce::Font (12.0f));
    g.drawText (ofx::tr ("l.discSpeed") + ": " + juce::String (juce::roundToInt (60000.0 * kLastHeadPos / timeMs)) + " rpm",
                juce::Rectangle<float> (16.0f, 16.0f, 260.0f, 18.0f), juce::Justification::centredLeft, false);
}
} // namespace ofx::delay
