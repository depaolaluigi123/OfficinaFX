#include "PlosiveReducerEditor.h"

#include "PlosiveReducerIds.h"

#include <ofx/core/Translations.h>

#include <algorithm>

namespace ofx::plosivereducer
{
namespace
{
    const juce::Colour kAccent { 0xffc98f6b };
    const juce::Colour kLowColour { 0xff8fb4c9 };
    constexpr float kLowFloorDb = -60.0f;
    constexpr float kReductionRangeDb = 30.0f;
} // namespace

// ------------------------------------------------------------------------------------------ history
HistoryView::HistoryView (juce::Colour a) : accent (a), low ((size_t) kPoints, kLowFloorDb), red ((size_t) kPoints, 0.0f)
{
    setInterceptsMouseClicks (false, false);
    linePath.preallocateSpace (3 * kPoints + 16);
    fillPath.preallocateSpace (3 * kPoints + 16);
}

void HistoryView::push (float lowDb, float reductionDb)
{
    low[(size_t) head] = std::clamp (lowDb, kLowFloorDb, 0.0f);
    red[(size_t) head] = std::clamp (reductionDb, 0.0f, kReductionRangeDb);
    head = (head + 1) % kPoints;
    repaint();
}

void HistoryView::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (b, 4.0f);

    const auto r = b.reduced (4.0f, 4.0f);
    // grid: -48, -36, -24, -12 dB
    g.setFont (juce::Font (9.0f));
    for (int k = 1; k <= 4; ++k)
    {
        const float y = r.getBottom() - r.getHeight() * (float) k * 12.0f / 60.0f;
        g.setColour (border);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim.withAlpha (0.7f));
        g.drawText (juce::String (-60 + 12 * k), (int) r.getRight() - 28, (int) y - 11, 26, 10, juce::Justification::centredRight, false);
    }

    const float dx = r.getWidth() / (float) (kPoints - 1);
    // reduction: bars hanging from the top
    const float barW = std::max (1.0f, dx);
    g.setColour (accent.withAlpha (0.75f));
    for (int i = 0; i < kPoints; ++i)
    {
        const float v = red[(size_t) ((head + i) % kPoints)];
        if (v > 0.05f)
            g.fillRect (r.getX() + dx * (float) i - barW * 0.5f, r.getY(), barW, r.getHeight() * v / kReductionRangeDb);
    }

    // low-band level
    linePath.clear();
    fillPath.clear();
    for (int i = 0; i < kPoints; ++i)
    {
        const float v = low[(size_t) ((head + i) % kPoints)];
        const float x = r.getX() + dx * (float) i;
        const float y = r.getBottom() - r.getHeight() * (v - kLowFloorDb) / (0.0f - kLowFloorDb);
        if (i == 0)
        {
            linePath.startNewSubPath (x, y);
            fillPath.startNewSubPath (x, r.getBottom());
            fillPath.lineTo (x, y);
        }
        else
        {
            linePath.lineTo (x, y);
            fillPath.lineTo (x, y);
        }
    }
    fillPath.lineTo (r.getRight(), r.getBottom());
    fillPath.closeSubPath();
    g.setColour (kLowColour.withAlpha (0.18f));
    g.fillPath (fillPath);
    g.setColour (kLowColour);
    g.strokePath (linePath, juce::PathStrokeType (1.4f));

    // legend
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    float x = r.getX() + 6.0f;
    const float ly = r.getBottom() - 14.0f;
    for (int k = 0; k < 2; ++k)
    {
        const auto text = ofx::tr (k == 0 ? "h.low" : "h.reduction");
        const int w = juce::Font (10.0f, juce::Font::bold).getStringWidth (text) + 4;
        g.setColour (k == 0 ? kLowColour : accent);
        g.fillRect (x, ly + 3.0f, 8.0f, 5.0f);
        g.setColour (textDim);
        g.drawText (text, (int) x + 11, (int) ly, w, 12, juce::Justification::centredLeft, false);
        x += 11.0f + (float) w + 8.0f;
    }
}

// ------------------------------------------------------------------------------------------ lamp
ThumpLamp::ThumpLamp (juce::Colour a) : accent (a)
{
    setInterceptsMouseClicks (false, false);
}

void ThumpLamp::setLit (bool lit)
{
    if (lit != on)
    {
        on = lit;
        repaint();
    }
}

void ThumpLamp::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    const float d = 10.0f;
    const juce::Rectangle<float> dot (b.getRight() - d - 2.0f, b.getCentreY() - d * 0.5f, d, d);
    if (on)
    {
        g.setColour (accent.withAlpha (0.25f));
        g.fillEllipse (dot.expanded (3.0f));
    }
    g.setColour (on ? accent.brighter (0.2f) : panelRaised);
    g.fillEllipse (dot);
    g.setColour (on ? accent : border);
    g.drawEllipse (dot, 1.0f);
    g.setColour (on ? text : textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (ofx::tr ("t.thump").toUpperCase(), 0, 0, (int) dot.getX() - 4, getHeight(), juce::Justification::centredRight, false);
}

// ------------------------------------------------------------------------------------------ editor
PlosiveReducerEditor::PlosiveReducerEditor (PlosiveReducerProcessor& p)
    : OfxEditorBase (p, 560, 320),
      proc (p),
      header (p.getState(), p.getPresets(), "Plosive Reducer", kAccent),
      panelIn ("p.input", kAccent),
      panelHistory ("p.history", kAccent),
      panelControl ("p.control", kAccent),
      panelOut ("p.output", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      history (kAccent),
      lamp (kAccent),
      sensitivityKnob (p.getState(), ids::sensitivity, "k.sensitivity", kAccent),
      reductionKnob (p.getState(), ids::reduction, "k.reduction", kAccent),
      frequencyKnob (p.getState(), ids::frequency, "k.frequency", kAccent),
      recoveryKnob (p.getState(), ids::recovery, "k.recovery", kAccent),
      outGainKnob (p.getState(), ids::outGain, "k.outGain", kAccent),
      monitorChoice (p.getState(), ids::monitor, "c.monitor")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 560, 40);
    place (panelIn, 8, 48, 56, 264);
    place (panelHistory, 72, 48, 320, 120);
    place (panelControl, 72, 176, 320, 136);
    place (panelOut, 400, 48, 152, 264);

    place (meterIn, 14, 76, 44, 230);
    place (history, 80, 72, 304, 88);
    place (lamp, 300, 50, 86, 18);

    place (sensitivityKnob, 80, 206, 70, 100);
    place (reductionKnob, 150, 198, 104, 112);
    place (frequencyKnob, 254, 206, 66, 100);
    place (recoveryKnob, 320, 206, 66, 100);

    place (meterOut, 406, 76, 44, 230);
    place (outGainKnob, 458, 76, 88, 104);
    place (monitorChoice, 462, 200, 80, 44);

    finishSetup();
    startTimerHz (30);
}

PlosiveReducerEditor::~PlosiveReducerEditor()
{
    stopTimer();
}

void PlosiveReducerEditor::update()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    history.push (m.take (kMeterLow), m.take (kMeterReduction));
    if (m.take (kMeterThump) > 0.5f)
        lampHold = 4;
    else if (lampHold > 0)
        --lampHold;
    lamp.setLit (lampHold > 0);
}
} // namespace ofx::plosivereducer
