#include "FETCompressorEditor.h"

#include <ofx/core/Translations.h>

namespace ofx::fetcompressor
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffd9605a }; // brick red
}

void SegmentLadder::setFraction (float f, const juce::String& r, const juce::String& c)
{
    f = juce::jlimit (0.0f, 1.0f, f);
    shown = f > shown ? f : juce::jmax (f, shown - 0.04f);
    if (f >= peak)
    {
        peak = f;
        hold = 24;
    }
    else if (--hold <= 0)
        peak = juce::jmax (f, peak - 0.02f);
    readout = r;
    caption = c;
    repaint();
}

void SegmentLadder::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (tr (caption), area.removeFromLeft (34.0f), juce::Justification::centredLeft, false);
    g.setColour (text);
    g.drawText (readout, area.removeFromRight (52.0f), juce::Justification::centredRight, false);

    const float gap = 2.0f;
    const float w = (area.getWidth() - gap * (float) (numSegments - 1)) / (float) numSegments;
    const int lit = juce::roundToInt (shown * (float) numSegments);
    const int pk = juce::jlimit (0, numSegments - 1, juce::roundToInt (peak * (float) numSegments) - 1);
    for (int s = 0; s < numSegments; ++s)
    {
        const float f = (float) s / (float) numSegments;
        const juce::Colour on = isReduction ? (f < 0.5f ? kAccent : f < 0.8f ? meterMid : meterHigh)
                                            : (f < 0.7f ? meterLow : f < 0.9f ? meterMid : meterHigh);
        const bool isOn = s < lit || (s == pk && peak > 0.0f);
        g.setColour (isOn ? on : border.withAlpha (0.7f));
        g.fillRect (area.getX() + (float) s * (w + gap), area.getY(), w, area.getHeight());
    }
}

FETCompressorEditor::FETCompressorEditor (FETCompressorProcessor& p)
    : OfxEditorBase (p, 800, 348),
      proc (p),
      header (p.getState(), p.getPresets(), "FET Compressor", kAccent),
      meterPanel ("panel.meter", kAccent),
      compPanel ("panel.comp", kAccent),
      colorPanel ("panel.color", kAccent)
{
    auto& st = p.getState();
    meterParam = st.getRawParameterValue (ids::meter);
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);

    meterPanel.setBounds (8, 48, 784, 100);
    compPanel.setBounds (8, 156, 560, 184);
    colorPanel.setBounds (576, 156, 216, 184);
    for (auto* c : { &meterPanel, &compPanel, &colorPanel })
        content.addAndMakeVisible (*c);
    content.addAndMakeVisible (mainLadder);
    mainLadder.setBounds (20, 74, 760, 30);
    content.addAndMakeVisible (inLadder);
    inLadder.setBounds (20, 112, 760, 20);

    auto knob = [&] (const char* id, const char* key, int x, int y)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, kAccent);
        content.addAndMakeVisible (*k);
        k->setBounds (x, y, 76, 94);
        controls.push_back (std::move (k));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, 36);
        controls.push_back (std::move (c));
    };

    knob (ids::input, "k.input", 20, 184);
    knob (ids::attack, "k.attack", 104, 184);
    knob (ids::release, "k.release", 188, 184);
    knob (ids::output, "k.output", 272, 184);
    choice (ids::ratio, "c.ratio", 366, 190, 90);
    choice (ids::meter, "c.meter", 466, 190, 90);
    {
        auto t = std::make_unique<OfxToggle> (st, ids::compOff, "t.compoff", kAccent);
        content.addAndMakeVisible (*t);
        t->setBounds (366, 256, 120, 22);
        controls.push_back (std::move (t));
    }
    knob (ids::analog, "k.analog", 588, 184);
    knob (ids::mix, "k.mix", 676, 184);
    choice (ids::revision, "c.revision", 596, 286, 110);

    finishSetup();
    startTimerHz (30);
}

FETCompressorEditor::~FETCompressorEditor()
{
    stopTimer();
}

void FETCompressorEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    const float gr = juce::jmax (0.0f, m.take (kMeterGr));
    const float in = juce::jmax (m.take (kMeterInL), m.take (kMeterInR));
    const float out = juce::jmax (m.take (kMeterOutL), m.take (kMeterOutR));
    peakOut = juce::jmax (-100.0f, out, peakOut - 1.0f);
    if ((int) meterParam->load() == kMeterOutMode)
        mainLadder.setFraction ((peakOut + 40.0f) / 46.0f, juce::String (peakOut, 1) + " dB", "m.out");
    else
        mainLadder.setFraction (gr / 24.0f, juce::String (gr, 1) + " dB", "m.gr");
    inLadder.setFraction ((juce::jmax (-100.0f, in) + 40.0f) / 46.0f, juce::String (juce::jmax (-99.9f, in), 1) + " dB", "m.in");
}
} // namespace ofx::fetcompressor
