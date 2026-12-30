#include "VibeEditor.h"

#include <ofx/gui/Theme.h>

namespace ofx::vibe
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffe0a93f };
}

void LampView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    const float light = juce::jlimit (0.0f, 1.0f, proc.getBrightness (0));
    const juce::Point<float> c (b.getCentreX(), b.getCentreY() - 8.0f);
    const float radius = std::min (b.getWidth(), b.getHeight()) * 0.22f;
    for (int k = 5; k >= 1; --k)
    {
        const float rr = radius * (1.0f + 0.35f * (float) k);
        g.setColour (kAccent.withAlpha (light * 0.07f));
        g.fillEllipse (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr);
    }
    g.setColour (juce::Colour (0xff3a2c18).interpolatedWith (juce::Colour (0xfffff0c0), light));
    g.fillEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius);
    g.setColour (border);
    g.drawEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, 1.5f);
    g.fillRect (c.x - radius * 0.55f, c.y + radius, radius * 1.1f, radius * 0.7f);
    juce::Path filament;
    filament.startNewSubPath (c.x - radius * 0.4f, c.y + radius * 0.8f);
    for (int i = 0; i <= 6; ++i)
        filament.lineTo (c.x - radius * 0.3f + radius * 0.1f * (float) i, c.y + (i % 2 == 0 ? -radius * 0.25f : radius * 0.05f));
    filament.lineTo (c.x + radius * 0.4f, c.y + radius * 0.8f);
    g.setColour (kAccent.brighter (light));
    g.strokePath (filament, juce::PathStrokeType (1.4f));
}

void ResponseView::paint (juce::Graphics& g)
{
    constexpr double top = 12.0, bottom = -66.0, minHz = 20.0, maxHz = 20000.0;
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    auto r = b.reduced (6.0f, 8.0f);
    const auto levels = r.removeFromLeft (24.0f);
    const auto rates = r.removeFromBottom (12.0f);
    auto xOf = [&] (double hz) { return r.getX() + (float) (std::log (hz / minHz) / std::log (maxHz / minHz)) * r.getWidth(); };
    auto yOf = [&] (double db) { return r.getY() + (float) ((top - juce::jlimit (bottom, top, db)) / (top - bottom)) * r.getHeight(); };
    g.setFont (juce::Font (9.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (border.withAlpha (0.6f));
        g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ xOf (f), rates.getCentreY() }), juce::Justification::centred, false);
    }
    for (int d = 12; d >= -60; d -= 12)
    {
        g.setColour (d == 0 ? textDim.withAlpha (0.8f) : border.withAlpha (0.6f));
        g.drawHorizontalLine ((int) yOf (d), r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (d), juce::Rectangle<float> (levels.getX(), yOf (d) - 5.0f, levels.getWidth() - 4.0f, 10.0f),
                    juce::Justification::centredRight, false);
    }
    auto draw = [&] (const std::function<double (double)>& fn, juce::Colour colour, float thickness)
    {
        if (! fn || fn (minHz) < -500.0)
            return;
        juce::Path p;
        const int points = std::max (32, (int) r.getWidth());
        for (int i = 0; i < points; ++i)
        {
            const double hz = minHz * std::pow (maxHz / minHz, (double) i / (points - 1));
            const juce::Point<float> at (xOf (hz), yOf (fn (hz)));
            if (i == 0)
                p.startNewSubPath (at);
            else
                p.lineTo (at);
        }
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (thickness));
    };
    draw (response, accent, 2.0f);
    draw (secondary, accent.withAlpha (0.55f).interpolatedWith (juce::Colours::white, 0.2f), 1.4f);
}

VibeEditor::VibeEditor (VibeProcessor& p)
    : OfxEditorBase (p, 700, 486),
      proc (p),
      header (p.getState(), p.getPresets(), "Vibe", kAccent),
      panelView ("p.lamp", kAccent),
      panelSweep ("p.sweep", kAccent),
      panelStages ("p.stages", kAccent),
      panelOut ("p.output", kAccent),
      lamp (p),
      modeSelect (p.getState(), ids::mode, kAccent),
      syncChoice (p.getState(), ids::sync, "k.sync"),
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
        if (juce::String (id) == ids::speed)
            syncedKnob = knobs.back().get();
    };
    curve.accent = kAccent;
    curve.response = [this] (double hz) { return responseDb (proc.readParams(), proc.getBrightness (0), 48000.0, hz); };
    curve.secondary = [this] (double hz)
    {
        const auto params = proc.readParams();
        return params.phaseDeg > 0.5 ? responseDb (params, proc.getBrightness (1), 48000.0, hz) : -1000.0;
    };
    place (header, 0, 0, 700, 40);
    place (panelView, 8, 48, 684, 188);
    place (lamp, 16, 72, 170, 156);
    place (curve, 194, 72, 490, 156);
    place (panelSweep, 8, 244, 346, 234);
    place (modeSelect, 18, 268, 326, 24);
    knob (ids::speed, "k.speed", 20, 298);
    knob (ids::intensity, "k.intensity", 100, 298);
    knob (ids::asymmetry, "k.asymmetry", 180, 298);
    knob (ids::inertia, "k.inertia", 260, 298);
    place (syncChoice, 20, 410, 150, 46);
    knob (ids::phase, "k.phase", 260, 388);
    place (panelStages, 362, 244, 168, 234);
    knob (ids::centre, "k.centre", 376, 270);
    knob (ids::spread, "k.spread", 454, 270);
    knob (ids::feedback, "k.feedback", 376, 366);
    knob (ids::drive, "k.drive", 454, 366);
    place (panelOut, 538, 244, 154, 234);
    knob (ids::mix, "k.mix", 546, 270);
    knob (ids::volume, "k.volume", 618, 270);
    place (meterIn, 568, 374, 40, 96);
    place (meterOut, 622, 374, 40, 96);
    finishSetup();
    timerCallback();
    startTimerHz (30);
}

void VibeEditor::timerCallback()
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
    lamp.repaint();
    curve.repaint();
}
} // namespace ofx::vibe
