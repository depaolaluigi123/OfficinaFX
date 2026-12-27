#include "ShimmerEditor.h"

#include "ShimmerIds.h"

#include <ofx/gui/Theme.h>

namespace ofx::shimmer
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff7fd0d9 };
    constexpr int kQuick[] = { -12, 5, 7, 12, 19, 24 };
}

void TailView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    auto get = [this] (const char* id) { return (double) proc.getState().getRawParameterValue (id)->load(); };
    const auto r = b.reduced (10.0f, 8.0f);
    const double decay = get (ids::decay), span = std::max (3.0, std::min (60.0, decay * 1.2));
    const bool frozen = get (ids::freeze) > 0.5;
    g.setFont (juce::Font (9.0f));
    for (int q = 0; q <= 4; ++q)
    {
        const float x = r.getX() + r.getWidth() * (float) q * 0.25f;
        g.setColour (border.withAlpha (0.6f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (juce::String (span * q * 0.25, 1) + (q == 4 ? " " + ofx::tr ("t.time") : juce::String()),
                    juce::Rectangle<float> (60.0f, 10.0f).withPosition (std::min (x + 2.0f, r.getRight() - 58.0f), r.getBottom() - 10.0f),
                    q == 4 ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
    }
    // the reverb itself: -60 dB after `decay` seconds
    juce::Path p;
    p.startNewSubPath (r.getX(), r.getBottom() - 14.0f);
    const float top = r.getY() + 4.0f, floorY = r.getBottom() - 14.0f;
    for (int i = 0; i <= 120; ++i)
    {
        const double t = span * i / 120.0;
        const double db = frozen ? 0.0 : -60.0 * t / decay;
        p.lineTo (r.getX() + r.getWidth() * (float) i / 120.0f, floorY - (floorY - top) * (float) std::max (0.0, 1.0 + db / 60.0));
    }
    p.lineTo (r.getRight(), floorY);
    p.closeSubPath();
    g.setColour (kAccent.withAlpha (0.18f + (float) std::min (0.3, (double) proc.getReturnLevel())));
    g.fillPath (p);
    g.setColour (kAccent);
    g.strokePath (p, juce::PathStrokeType (1.4f));
    // the climb: each pass through the shifters adds the interval once more
    const double pass = 0.12 * get (ids::size) + get (ids::build) * 0.001 + 0.05, amount = get (ids::amount) * 0.01;
    for (int v = 0; v < 2; ++v)
    {
        const double level = get (v == 0 ? ids::levelA : ids::levelB) * 0.01 * amount;
        const double st = get (v == 0 ? ids::pitchA : ids::pitchB);
        if (level <= 0.0)
            continue;
        for (int k = 1; k <= 6; ++k)
        {
            const double t = pass * k * span / 8.0;
            const double height = 0.5 + st * k / 144.0;
            if (t > span || height < 0.02 || height > 0.98)
                break;
            const float x = r.getX() + (float) (t / span) * r.getWidth() + 8.0f + 6.0f * (float) v;
            const float y = floorY - (floorY - top) * (float) height;
            const float rad = 2.0f + 5.0f * (float) std::sqrt (level) * (1.0f - 0.12f * (float) k);
            g.setColour ((v == 0 ? text : juce::Colour (0xffe0b46a)).withAlpha (1.0f - 0.13f * (float) k));
            g.fillEllipse (x - rad, y - rad, 2.0f * rad, 2.0f * rad);
        }
    }
}

ShimmerEditor::ShimmerEditor (ShimmerProcessor& p)
    : OfxEditorBase (p, 832, 546),
      proc (p),
      header (p.getState(), p.getPresets(), "Shimmer", kAccent),
      panelView ("p.picture", kAccent),
      panelA ("p.voiceA", kAccent),
      panelB ("p.voiceB", kAccent),
      panelShimmer ("p.shimmer", kAccent),
      panelSpace ("p.space", kAccent),
      panelColour ("p.colour", kAccent),
      panelOut ("p.output", kAccent),
      view (p),
      preSync (p.getState(), ids::preSync, "k.preSync"),
      freeze (p.getState(), ids::freeze, "k.freeze", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    auto knob = [&] (const char* id, const char* key, int x, int y)
    {
        knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), id, key, kAccent));
        place (*knobs.back(), x, y, 62, 88);
        if (juce::String (id) == ids::preDelay)
            syncedKnob = knobs.back().get();
    };
    place (header, 0, 0, 832, 40);
    place (panelView, 8, 48, 384, 152);
    place (view, 16, 72, 368, 120);

    for (int v = 0; v < 2; ++v)
    {
        const int x = 400 + v * 214;
        place (v == 0 ? panelA : panelB, x, 48, v == 0 ? 208 : 210, 152);
        knob (v == 0 ? ids::pitchA : ids::pitchB, "k.interval", x + 6, 70);
        knob (v == 0 ? ids::fineA : ids::fineB, "k.fine", x + 72, 70);
        knob (v == 0 ? ids::levelA : ids::levelB, "k.level", x + 138, 70);
        for (int q = 0; q < 6; ++q)
        {
            const int st = kQuick[q];
            auto button = std::make_unique<juce::TextButton> ((st > 0 ? "+" : "") + juce::String (st));
            auto* param = p.getState().getParameter (v == 0 ? ids::pitchA : ids::pitchB);
            button->onClick = [param, st]
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->convertTo0to1 ((float) st));
                param->endChangeGesture();
            };
            place (*button, x + 6 + q * 33, 168, 31, 22);
            quick.push_back (std::move (button));
        }
    }

    place (panelShimmer, 8, 208, 208, 158);
    knob (ids::amount, "k.amount", 36, 232);
    knob (ids::build, "k.build", 122, 232);
    place (freeze, 24, 332, 176, 24);
    place (panelSpace, 224, 208, 600, 158);
    knob (ids::decay, "k.decay", 236, 232);
    knob (ids::size, "k.size", 306, 232);
    knob (ids::preDelay, "k.preDelay", 376, 232);
    place (preSync, 450, 246, 108, 46);
    knob (ids::diffusion, "k.diffusion", 572, 232);
    knob (ids::dampLow, "k.dampLow", 652, 232);
    knob (ids::dampHigh, "k.dampHigh", 732, 232);

    place (panelColour, 8, 374, 414, 164);
    knob (ids::tone, "k.tone", 30, 400);
    knob (ids::modDepth, "k.modDepth", 130, 400);
    knob (ids::modRate, "k.modRate", 230, 400);
    knob (ids::duck, "k.duck", 330, 400);
    place (panelOut, 430, 374, 394, 164);
    knob (ids::width, "k.width", 456, 400);
    knob (ids::mix, "k.mix", 546, 400);
    place (meterIn, 690, 398, 40, 130);
    place (meterOut, 750, 398, 40, 130);
    finishSetup();
    timerCallback();
    startTimerHz (20);
}

void ShimmerEditor::timerCallback()
{
    const bool synced = proc.getState().getRawParameterValue (ids::preSync)->load() > 0.5f;
    syncedKnob->setEnabled (! synced);
    syncedKnob->setAlpha (synced ? 0.35f : 1.0f);
    auto& m = proc.getMeters();
    auto level = [&m] (int slot) { const float v = m.take (slot); return v < -150.0f ? -100.0f : v; };
    meterIn.setValue (0, level (kMeterInL));
    meterIn.setValue (1, level (kMeterInR));
    meterOut.setValue (0, level (kMeterOutL));
    meterOut.setValue (1, level (kMeterOutR));
    view.repaint();
}
} // namespace ofx::shimmer
