#include "FreqShiftEditor.h"

#include "FreqShiftIds.h"

#include <cmath>

namespace ofx::fshift
{
namespace
{
    const juce::Colour kAccent { 0xffb58bd6 };
    constexpr double kViewMaxHz = 4000.0;
    constexpr int kMaxLines = 64;
    const double kPartials[3] = { 500.0, 1000.0, 1500.0 };
    const double kPartialAmp[3] = { 1.0, 0.7, 0.45 };

    double binomial (int n, int k)
    {
        double r = 1.0;
        for (int i = 1; i <= k; ++i)
            r = r * (double) (n - k + i) / (double) i;
        return r;
    }
} // namespace

SpectrumSketch::SpectrumSketch (juce::AudioProcessorValueTreeState& state, juce::Colour accentColour)
    : pMode (state.getRawParameterValue (ids::mode)),
      pFreq (state.getRawParameterValue (ids::frequency)),
      pFine (state.getRawParameterValue (ids::fine)),
      pSpread (state.getRawParameterValue (ids::spread)),
      pFeedback (state.getRawParameterValue (ids::feedback)),
      accent (accentColour)
{
}

/** Lines of one channel: the shifted input and the repeats made by the feedback (each pass shifts once more). */
int SpectrumSketch::collect (double shiftHz, Line* out, int capacity) const
{
    const bool ring = pMode->load() > 0.5f;
    const double fb = (double) pFeedback->load() * 0.01;
    int n = 0;
    for (int pass = 1; pass <= 5; ++pass)
    {
        const double gain = std::pow (fb, (double) (pass - 1));
        if (gain < 0.03)
            break;
        for (int p = 0; p < 3; ++p)
        {
            if (! ring)
            {
                if (n < capacity)
                    out[n++] = { kPartials[p] + shiftHz * pass, gain * kPartialAmp[p] };
            }
            else
                for (int m = -pass; m <= pass; m += 2)
                    if (n < capacity)
                        out[n++] = { kPartials[p] + shiftHz * m,
                                     gain * kPartialAmp[p] * binomial (pass, (pass + m) / 2) / std::pow (2.0, (double) pass) };
        }
    }
    return n;
}

void SpectrumSketch::drawHalf (juce::Graphics& g, juce::Rectangle<float> area, double shiftHz, bool up)
{
    using namespace gui::theme;
    const float base = up ? area.getBottom() : area.getY();
    const float dir = up ? -1.0f : 1.0f;
    const float h = area.getHeight();
    auto xOf = [&] (double hz) { return area.getX() + (float) (std::abs (hz) / kViewMaxHz) * area.getWidth(); };

    // input partials
    g.setColour (textDim.withAlpha (0.8f));
    for (int p = 0; p < 3; ++p)
    {
        const float x = xOf (kPartials[p]);
        g.drawLine (x, base, x, base + dir * h * (float) kPartialAmp[p], 2.0f);
    }

    Line lines[kMaxLines];
    const int count = collect (shiftHz, lines, kMaxLines);
    for (int i = 0; i < count; ++i)
    {
        const double hz = std::abs (lines[i].hz);
        if (hz > kViewMaxHz)
            continue;
        const float len = h * (float) std::pow (std::min (1.0, lines[i].amp), 0.7);
        const float x = xOf (hz);
        const bool folded = lines[i].hz < 0.0; // a negative result is heard as its mirror image
        g.setColour (accent.withAlpha (folded ? 0.55f : 0.95f).withMultipliedAlpha (i < 3 ? 1.0f : 0.8f));
        g.drawLine (x, base, x, base + dir * len, 2.0f);
    }
}

void SpectrumSketch::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    auto b = getLocalBounds().toFloat();
    g.setColour (panel.darker (0.2f));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

    auto plot = b.reduced (10.0f, 8.0f);
    plot.removeFromBottom (12.0f); // axis labels
    const double shift = (double) pFreq->load() + (double) pFine->load();
    const double spread = (double) pSpread->load() * 0.01;
    const bool both = spread > 0.0;

    // frequency grid and labels
    g.setFont (juce::Font (9.5f));
    for (int k = 0; k <= 4; ++k)
    {
        const float x = plot.getX() + plot.getWidth() * (float) k / 4.0f;
        g.setColour (border.withAlpha (0.8f));
        g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
        g.setColour (textDim);
        const juce::String label = k == 0 ? "0" : juce::String (k) + "k";
        g.drawText (label, juce::Rectangle<float> (30.0f, 11.0f).withCentre ({ x, plot.getBottom() + 7.0f }).toNearestInt(),
                    juce::Justification::centred, false);
    }

    if (both)
    {
        const float mid = plot.getCentreY();
        drawHalf (g, plot.withBottom (mid - 1.0f), shift, true);
        drawHalf (g, plot.withTop (mid + 1.0f), shift * (1.0 - 2.0 * spread), false);
        g.setColour (border.brighter (0.2f));
        g.drawLine (plot.getX(), mid, plot.getRight(), mid, 1.0f);
        g.setColour (textDim);
        g.setFont (juce::Font (9.5f, juce::Font::bold));
        g.drawText ("L", juce::Rectangle<int> ((int) plot.getX() + 2, (int) plot.getY(), 14, 12), juce::Justification::centredLeft, false);
        g.drawText ("R", juce::Rectangle<int> ((int) plot.getX() + 2, (int) plot.getBottom() - 12, 14, 12), juce::Justification::centredLeft, false);
    }
    else
    {
        g.setColour (border.brighter (0.2f));
        g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getBottom(), 1.0f);
        drawHalf (g, plot, shift, true);
    }

    // legend
    g.setFont (juce::Font (10.0f));
    auto legend = plot.removeFromTop (12.0f).removeFromRight (160.0f);
    g.setColour (textDim);
    g.fillRect (legend.removeFromLeft (10.0f).withSizeKeepingCentre (8.0f, 3.0f));
    g.drawText (ofx::tr ("v.input"), legend.removeFromLeft (52.0f).toNearestInt(), juce::Justification::centredLeft, false);
    g.setColour (accent);
    g.fillRect (legend.removeFromLeft (10.0f).withSizeKeepingCentre (8.0f, 3.0f));
    g.drawText (ofx::tr ("v.output"), legend.toNearestInt(), juce::Justification::centredLeft, false);
}

FrequencyShifterEditor::FrequencyShifterEditor (FrequencyShifterProcessor& p)
    : OfxEditorBase (p, 680, 380),
      proc (p),
      header (p.getState(), p.getPresets(), "Frequency Shifter", kAccent),
      panelShift ("p.shift", kAccent),
      panelMotion ("p.motion", kAccent),
      panelFeedback ("p.feedback", kAccent),
      panelOut ("p.output", kAccent),
      sketch (p.getState(), kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      frequencyKnob (p.getState(), ids::frequency, "k.frequency", kAccent),
      fineKnob (p.getState(), ids::fine, "k.fine", kAccent),
      spreadKnob (p.getState(), ids::spread, "k.spread", kAccent),
      lfoRateKnob (p.getState(), ids::lfoRate, "k.lfoRate", kAccent),
      lfoDepthKnob (p.getState(), ids::lfoDepth, "k.lfoDepth", kAccent),
      feedbackKnob (p.getState(), ids::feedback, "k.feedback", kAccent),
      delayKnob (p.getState(), ids::delayTime, "k.delayTime", kAccent),
      mixKnob (p.getState(), ids::mix, "k.mix", kAccent),
      gainKnob (p.getState(), ids::outGain, "k.outGain", kAccent),
      modeSelect (p.getState(), ids::mode, kAccent),
      waveformChoice (p.getState(), ids::waveform, "c.waveform"),
      divisionChoice (p.getState(), ids::division, "c.division"),
      syncToggle (p.getState(), ids::sync, "t.sync", kAccent)
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 680, 40);

    place (panelShift, 8, 48, 200, 324);
    place (modeSelect, 18, 76, 180, 26);
    place (frequencyKnob, 36, 110, 144, 150);
    place (fineKnob, 18, 270, 88, 94);
    place (spreadKnob, 110, 270, 88, 94);

    place (sketch, 216, 48, 456, 100);

    place (panelMotion, 216, 156, 144, 216);
    place (lfoRateKnob, 222, 182, 66, 92);
    place (lfoDepthKnob, 288, 182, 66, 92);
    place (waveformChoice, 224, 290, 128, 44);

    place (panelFeedback, 368, 156, 166, 216);
    place (feedbackKnob, 374, 182, 76, 92);
    place (delayKnob, 450, 182, 76, 92);
    place (syncToggle, 376, 284, 150, 22);
    place (divisionChoice, 376, 314, 150, 44);

    place (panelOut, 542, 156, 130, 216);
    place (meterIn, 548, 182, 24, 182);
    place (mixKnob, 574, 182, 54, 92);
    place (gainKnob, 574, 276, 54, 92);
    place (meterOut, 636, 182, 24, 182);

    frequencyKnob.setDoubleClickValue (0.0);
    fineKnob.setDoubleClickValue (0.0);

    finishSetup();
    startTimerHz (30);
}

FrequencyShifterEditor::~FrequencyShifterEditor()
{
    stopTimer();
}

void FrequencyShifterEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    sketch.repaint();
}
} // namespace ofx::fshift
