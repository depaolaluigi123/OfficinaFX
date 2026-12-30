#include "SwellEditor.h"

#include <ofx/gui/Theme.h>

namespace ofx::swell
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff8fd09a };
}

void EnvelopeView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    const auto r = b.reduced (8.0f, 8.0f);
    auto yDb = [&] (double db) { return r.getBottom() - (float) juce::jlimit (0.0, 1.0, (db + 80.0) / 80.0) * r.getHeight(); };
    for (int s = 1; s < 5; ++s)
    {
        g.setColour (border.withAlpha (0.5f));
        g.drawVerticalLine ((int) (r.getRight() - r.getWidth() * (float) s / 5.0f), r.getY(), r.getBottom());
    }
    juce::Path level, gain;
    constexpr int points = 500;
    level.startNewSubPath (r.getX(), r.getBottom());
    for (int i = 0; i <= points; ++i)
    {
        const auto h = proc.history (points - i);
        const float x = r.getX() + r.getWidth() * (float) i / (float) points;
        level.lineTo (x, yDb (20.0 * std::log10 ((double) h.first + 1.0e-6)));
        const float gy = r.getBottom() - h.second * r.getHeight();
        if (i == 0)
            gain.startNewSubPath (x, gy);
        else
            gain.lineTo (x, gy);
    }
    level.lineTo (r.getRight(), r.getBottom());
    level.closeSubPath();
    g.setColour (textDim.withAlpha (0.3f));
    g.fillPath (level);
    const float ty = yDb (proc.getState().getRawParameterValue (ids::threshold)->load());
    const float dashes[] = { 4.0f, 4.0f };
    g.setColour (textDim);
    g.drawDashedLine ({ r.getX(), ty, r.getRight(), ty }, dashes, 2);
    g.setColour (kAccent);
    g.strokePath (gain, juce::PathStrokeType (2.0f));
}

SwellEditor::SwellEditor (SwellProcessor& p)
    : OfxEditorBase (p, 790, 500),
      proc (p),
      header (p.getState(), p.getPresets(), "Swell", kAccent),
      panelView ("p.envelope", kAccent),
      panelSwell ("p.swell", kAccent),
      panelTrigger ("p.trigger", kAccent),
      panelFilter ("p.filter", kAccent),
      panelOut ("p.output", kAccent),
      view (p),
      syncChoice (p.getState(), ids::sync, "k.sync"),
      curveChoice (p.getState(), ids::curve, "k.curve"),
      retriggerChoice (p.getState(), ids::retrigger, "k.retrigger"),
      sourceChoice (p.getState(), ids::source, "k.source"),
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
        if (juce::String (id) == ids::attack)
            syncedKnob = knobs.back().get();
    };
    place (header, 0, 0, 790, 40);
    place (panelView, 8, 48, 774, 190);
    place (view, 16, 72, 758, 158);
    place (panelSwell, 8, 246, 292, 246);
    knob (ids::attack, "k.attack", 20, 272);
    knob (ids::depth, "k.depth", 92, 272);
    knob (ids::release, "k.release", 164, 272);
    place (syncChoice, 24, 376, 126, 46);
    place (curveChoice, 160, 376, 126, 46);
    knob (ids::lookAhead, "k.lookAhead", 232, 272);
    place (panelTrigger, 308, 246, 240, 246);
    knob (ids::sensitivity, "k.sensitivity", 318, 272);
    knob (ids::threshold, "k.threshold", 396, 272);
    knob (ids::hold, "k.hold", 474, 272);
    place (retriggerChoice, 326, 376, 204, 46);
    place (sourceChoice, 326, 430, 204, 46);
    place (panelFilter, 556, 246, 92, 246);
    knob (ids::filter, "k.filter", 571, 272);
    knob (ids::resonance, "k.resonance", 571, 382);
    place (panelOut, 656, 246, 126, 246);
    knob (ids::mix, "k.mix", 656, 272);
    knob (ids::output, "k.output", 718, 272);
    place (meterIn, 670, 376, 40, 106);
    place (meterOut, 728, 376, 40, 106);
    finishSetup();
    timerCallback();
    startTimerHz (30);
}

void SwellEditor::timerCallback()
{
    const bool synced = proc.getState().getRawParameterValue (ids::sync)->load() > 0.5f;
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
} // namespace ofx::swell
