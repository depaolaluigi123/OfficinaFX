#include "OptoCompressorEditor.h"

#include <ofx/core/Translations.h>

namespace ofx::optocompressor
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffe0a84a }; // amber
    constexpr int kSegments = 28;
}

void CellLamp::setState (float fraction, float glow, const juce::String& text, const juce::String& key)
{
    fraction = juce::jlimit (0.0f, 1.0f, fraction);
    shownFraction += (fraction - shownFraction) * (fraction > shownFraction ? 0.6f : 0.15f);
    shownGlow += (juce::jlimit (0.0f, 1.0f, glow) - shownGlow) * 0.25f;
    readout = text;
    captionKey = key;
    repaint();
}

void CellLamp::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto centre = b.getCentre().translated (0.0f, -6.0f);
    const float ringR = juce::jmin (b.getWidth(), b.getHeight() - 20.0f) * 0.5f - 4.0f;

    // LED ring: 28 short radial bars over 270 degrees, lit up to the current value
    const float start = juce::MathConstants<float>::pi * 0.75f;
    const float sweep = juce::MathConstants<float>::pi * 1.5f;
    for (int s = 0; s < kSegments; ++s)
    {
        const float f = (float) s / (float) (kSegments - 1);
        const float a = start + sweep * f;
        const bool lit = f <= shownFraction + 0.001f && shownFraction > 0.0f;
        const juce::Colour c = f < 0.55f ? kAccent : f < 0.8f ? meterMid : meterHigh;
        g.setColour (lit ? c : border);
        const juce::Point<float> p0 (centre.x + std::sin (a) * (ringR - 9.0f), centre.y - std::cos (a) * (ringR - 9.0f));
        const juce::Point<float> p1 (centre.x + std::sin (a) * ringR, centre.y - std::cos (a) * ringR);
        g.drawLine ({ p0, p1 }, 4.0f);
    }

    // the lamp itself: a dark lens with an amber radial glow that follows the reduction
    const float lensR = ringR - 18.0f;
    g.setColour (juce::Colour (0xff0e0f11));
    g.fillEllipse (centre.x - lensR, centre.y - lensR, lensR * 2.0f, lensR * 2.0f);
    juce::ColourGradient glow (kAccent.withAlpha (0.15f + 0.8f * shownGlow), centre.x, centre.y,
                               juce::Colours::transparentBlack, centre.x + lensR, centre.y, true);
    g.setGradientFill (glow);
    g.fillEllipse (centre.x - lensR, centre.y - lensR, lensR * 2.0f, lensR * 2.0f);
    g.setColour (border);
    g.drawEllipse (centre.x - lensR, centre.y - lensR, lensR * 2.0f, lensR * 2.0f, 1.5f);

    g.setColour (text);
    g.setFont (juce::Font (22.0f, juce::Font::bold));
    g.drawText (readout, juce::Rectangle<float> (centre.x - lensR, centre.y - 14.0f, lensR * 2.0f, 26.0f),
                juce::Justification::centred, false);
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (tr (captionKey), juce::Rectangle<float> (b.getX(), b.getBottom() - 18.0f, b.getWidth(), 16.0f),
                juce::Justification::centred, false);
}

OptoCompressorEditor::OptoCompressorEditor (OptoCompressorProcessor& p)
    : OfxEditorBase (p, 800, 330),
      proc (p),
      header (p.getState(), p.getPresets(), "Opto Compressor", kAccent),
      cellPanel ("panel.cell", kAccent),
      levelerPanel ("panel.leveler", kAccent),
      colorPanel ("panel.color", kAccent)
{
    auto& st = p.getState();
    vuParam = st.getRawParameterValue (ids::vuMode);
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);

    cellPanel.setBounds (8, 48, 260, 270);
    levelerPanel.setBounds (276, 48, 516, 130);
    colorPanel.setBounds (276, 186, 516, 132);
    for (auto* c : { &cellPanel, &levelerPanel, &colorPanel })
        content.addAndMakeVisible (*c);
    content.addAndMakeVisible (lamp);
    lamp.setBounds (16, 74, 244, 236);

    auto knob = [&] (const char* id, const char* key, int x, int y)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, kAccent);
        content.addAndMakeVisible (*k);
        k->setBounds (x, y, 76, 92);
        controls.push_back (std::move (k));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, 36);
        controls.push_back (std::move (c));
    };

    knob (ids::peakReduction, "k.peak", 290, 76);
    knob (ids::gain, "k.gain", 376, 76);
    choice (ids::mode, "c.mode", 480, 84, 140);
    choice (ids::cell, "c.cell", 640, 84, 140);

    knob (ids::hfEmphasis, "k.hf", 290, 214);
    knob (ids::analog, "k.analog", 376, 214);
    knob (ids::mix, "k.mix", 462, 214);
    knob (ids::outGain, "k.output", 548, 214);
    choice (ids::vuMode, "c.vu", 650, 224, 130);

    finishSetup();
    startTimerHz (30);
}

OptoCompressorEditor::~OptoCompressorEditor()
{
    stopTimer();
}

void OptoCompressorEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    const float gr = juce::jmax (0.0f, m.take (kMeterGr));
    const float in = juce::jmax (m.take (kMeterInL), m.take (kMeterInR));
    const float out = juce::jmax (m.take (kMeterOutL), m.take (kMeterOutR));
    peakIn = juce::jmax (-100.0f, in, peakIn - 1.5f);
    peakOut = juce::jmax (-100.0f, out, peakOut - 1.5f);
    const int mode = (int) vuParam->load();
    if (mode == kVuIn)
        lamp.setState ((peakIn + 40.0f) / 40.0f, gr / 20.0f, juce::String (peakIn, 1), "v.in");
    else if (mode == kVuOut)
        lamp.setState ((peakOut + 40.0f) / 40.0f, gr / 20.0f, juce::String (peakOut, 1), "v.out");
    else
        lamp.setState (gr / 20.0f, gr / 20.0f, juce::String (gr, 1), "v.gr");
}
} // namespace ofx::optocompressor
