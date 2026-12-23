#include "SmoothCompressorEditor.h"

#include <ofx/core/Translations.h>

namespace ofx::smoothcompressor
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff62c9a0 }; // mint
    constexpr int kHistoryPoints = 240;
    constexpr float kHistoryRange = 24.0f;
    constexpr float kLo = -60.0f, kHi = 0.0f;
}

GrHistory::GrHistory() : values ((size_t) kHistoryPoints, 0.0f)
{
    setInterceptsMouseClicks (false, false);
}

void GrHistory::push (float db)
{
    values[head] = juce::jlimit (0.0f, kHistoryRange, db);
    head = (head + 1) % values.size();
    repaint();
}

void GrHistory::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101214));
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (border);
    for (int t = 1; t < 4; ++t)
        g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) t / 4.0f), b.getX(), b.getRight());
    g.setColour (textDim);
    g.setFont (juce::Font (9.0f));
    for (int t = 1; t < 4; ++t)
        g.drawText (juce::String (juce::roundToInt (kHistoryRange * (float) t / 4.0f)) + " " + tr ("g.scale"),
                    juce::Rectangle<float> (b.getX() + 4.0f, b.getY() + b.getHeight() * (float) t / 4.0f - 11.0f, 50.0f, 11.0f),
                    juce::Justification::centredLeft, false);

    juce::Path area;
    const float w = b.getWidth() / (float) (values.size() - 1);
    area.startNewSubPath (b.getX(), b.getY());
    for (size_t i = 0; i < values.size(); ++i)
    {
        const float v = values[(head + i) % values.size()];
        area.lineTo (b.getX() + w * (float) i, b.getY() + b.getHeight() * v / kHistoryRange);
    }
    area.lineTo (b.getRight(), b.getY());
    area.closeSubPath();
    g.setColour (kAccent.withAlpha (0.28f));
    g.fillPath (area);
    g.setColour (kAccent);
    g.strokePath (area, juce::PathStrokeType (1.4f));
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

void TransferView::setCurve (float t, float r, float k)
{
    thr = t;
    ratio = r;
    knee = k;
}

void TransferView::setPoint (float in, float gr)
{
    pointIn = in;
    pointGr = gr;
    repaint();
}

void TransferView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (4.0f);
    const float side = juce::jmin (b.getWidth(), b.getHeight());
    const auto plot = juce::Rectangle<float> (b.getCentreX() - side * 0.5f, b.getY(), side, side);
    g.setColour (juce::Colour (0xff101214));
    g.fillRoundedRectangle (plot, 4.0f);
    auto X = [&] (float db) { return plot.getX() + plot.getWidth() * (db - kLo) / (kHi - kLo); };
    auto Y = [&] (float db) { return plot.getBottom() - plot.getHeight() * (db - kLo) / (kHi - kLo); };
    g.setColour (border);
    for (int t = 1; t < 6; ++t)
    {
        const float db = kLo + (kHi - kLo) * (float) t / 6.0f;
        g.drawVerticalLine ((int) X (db), plot.getY(), plot.getBottom());
        g.drawHorizontalLine ((int) Y (db), plot.getX(), plot.getRight());
    }
    g.setColour (textDim.withAlpha (0.6f)); // unity
    g.drawLine (X (kLo), Y (kLo), X (kHi), Y (kHi), 1.0f);
    g.drawVerticalLine ((int) X (thr), plot.getY(), plot.getBottom());

    juce::Path p;
    for (int i = 0; i <= 120; ++i)
    {
        const float in = kLo + (kHi - kLo) * (float) i / 120.0f;
        const float out = in - (float) Engine::gainReduction (in, thr, ratio, knee);
        if (i == 0)
            p.startNewSubPath (X (in), Y (out));
        else
            p.lineTo (X (in), Y (out));
    }
    g.setColour (kAccent);
    g.strokePath (p, juce::PathStrokeType (2.0f));
    if (pointIn > kLo)
    {
        g.setColour (text);
        const float px = X (juce::jlimit (kLo, kHi, pointIn)), py = Y (juce::jlimit (kLo, kHi, pointIn - pointGr));
        g.fillEllipse (px - 4.0f, py - 4.0f, 8.0f, 8.0f);
    }
    g.setColour (border);
    g.drawRoundedRectangle (plot, 4.0f, 1.0f);
}

template <class T, class... Args>
T* SmoothCompressorEditor::add (const juce::Rectangle<int>& normal, const juce::Rectangle<int>& simple, bool inSimple, Args&&... args)
{
    auto c = std::make_unique<T> (std::forward<Args> (args)...);
    T* raw = c.get();
    content.addAndMakeVisible (*c);
    controls.push_back (std::move (c));
    items.push_back ({ raw, normal, simple, inSimple });
    return raw;
}

SmoothCompressorEditor::SmoothCompressorEditor (SmoothCompressorProcessor& p)
    : OfxEditorBase (p, 880, 404),
      proc (p),
      header (p.getState(), p.getPresets(), "Smooth Compressor", kAccent),
      historyPanel ("panel.history", kAccent),
      curvePanel ("panel.curve", kAccent),
      controlsPanel ("panel.controls", kAccent)
{
    auto& st = p.getState();
    simpleParam = st.getRawParameterValue (ids::simple);
    thrParam = st.getRawParameterValue (ids::threshold);
    ratioParam = st.getRawParameterValue (ids::ratio);
    charParam = st.getRawParameterValue (ids::character);

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 880, 40);
    historyPanel.setBounds (8, 48, 560, 170);
    curvePanel.setBounds (576, 48, 296, 170);
    controlsPanel.setBounds (8, 226, 864, 170);
    for (auto* c : { &historyPanel, &curvePanel, &controlsPanel })
        content.addAndMakeVisible (*c);
    content.addAndMakeVisible (history);
    history.setBounds (16, 74, 544, 136);
    content.addAndMakeVisible (curve);
    curve.setBounds (584, 72, 280, 140);

    using R = juce::Rectangle<int>;
    const R none;
    auto knob = [&] (const char* id, const char* key, int x, R simple = {})
    {
        add<OfxKnob> (R (x, 250, 76, 94), simple, ! simple.isEmpty(), st, id, key, kAccent);
    };
    knob (ids::threshold, "k.threshold", 16, R (260, 262, 100, 100));
    knob (ids::ratio, "k.ratio", 94);
    knob (ids::attack, "k.attack", 172, R (500, 262, 100, 100));
    knob (ids::release, "k.release", 250);
    knob (ids::punch, "k.punch", 328);
    knob (ids::makeup, "k.makeup", 406, R (380, 262, 100, 100));
    knob (ids::analog, "k.analog", 484);
    knob (ids::mix, "k.mix", 562);
    knob (ids::outGain, "k.output", 640);
    add<OfxChoice> (R (730, 246, 134, 36), none, false, st, ids::character, "c.character");
    add<OfxChoice> (R (730, 290, 134, 36), none, false, st, ids::tone, "c.tone");
    add<OfxChoice> (R (730, 334, 134, 36), none, false, st, ids::releaseSync, "c.sync");
    add<OfxToggle> (R (16, 354, 130, 22), none, false, st, ids::autoRelease, "t.autorelease", kAccent);
    add<OfxToggle> (R (156, 354, 130, 22), none, false, st, ids::autoMakeup, "t.automakeup", kAccent);
    add<OfxToggle> (R (296, 354, 110, 22), none, false, st, ids::limiter, "t.limiter", kAccent);
    add<OfxToggle> (R (416, 354, 130, 22), R (16, 366, 130, 22), true, st, ids::simple, "t.simple", kAccent);

    lastSimple = simpleParam->load() > 0.5f;
    applyLayout (lastSimple);
    finishSetup();
    startTimerHz (30);
}

SmoothCompressorEditor::~SmoothCompressorEditor()
{
    stopTimer();
}

void SmoothCompressorEditor::applyLayout (bool simple)
{
    for (auto& it : items)
    {
        it.component->setVisible (! simple || it.inSimple);
        it.component->setBounds (simple && it.inSimple ? it.simple : it.normal);
    }
}

void SmoothCompressorEditor::refreshFromMeters()
{
    const bool simple = simpleParam->load() > 0.5f;
    if (simple != lastSimple)
    {
        lastSimple = simple;
        applyLayout (simple);
    }
    auto& m = proc.getMeters();
    const float gr = juce::jmax (0.0f, m.take (kMeterGr));
    const float in = juce::jmax (m.take (kMeterInL), m.take (kMeterInR));
    m.take (kMeterOutL), m.take (kMeterOutR), m.take (kMeterGr2);
    inLevel = juce::jmax (in, inLevel - 2.0f);
    history.push (gr);
    const float ratio = ratioParam->load();
    curve.setCurve (thrParam->load(), ratio, (float) Engine::kneeDb ((int) charParam->load(), ratio));
    curve.setPoint (inLevel, gr);
}
} // namespace ofx::smoothcompressor
