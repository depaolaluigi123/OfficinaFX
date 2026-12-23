#include "UpwardDownwardCompressorProcessor.h"

#include "UpwardDownwardCompressorEditor.h"
#include "UpwardDownwardCompressorIds.h"
#include "UpwardDownwardCompressorPresets.h"
#include "UpwardDownwardCompressorStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::upwarddownwardcompressor
{
using namespace core;

enum P { pLowLevel, pLowThr, pHighLevel, pHighThr, pLeveler, pSpeed, pGate, pGateThr, pOut, pCeiling };

juce::AudioProcessor::BusesProperties UpwardDownwardCompressorProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout UpwardDownwardCompressorProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::lowLevel, "Low level", linearRange (0.f, 100.f, 0.1f), 0.f, "%", 0));
    l.add (makeFloat (ids::lowThr, "Low threshold", linearRange (-60.f, -10.f, 0.1f), -40.f, "dB", 1));
    l.add (makeFloat (ids::highLevel, "High level", linearRange (0.f, 100.f, 0.1f), 0.f, "%", 0));
    l.add (makeFloat (ids::highThr, "High threshold", linearRange (-40.f, 0.f, 0.1f), -12.f, "dB", 1));
    l.add (makeBool (ids::leveler, "Slow leveling", false));
    l.add (makeChoice (ids::levelerSpeed, "Slow leveling speed", { "Slow", "Medium", "Fast" }, kMedium));
    l.add (makeBool (ids::gate, "Gate guard", true));
    l.add (makeFloat (ids::gateThr, "Gate threshold", linearRange (-90.f, -30.f, 0.1f), -60.f, "dB", 1));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.f, 24.f, 0.1f), 0.f, "dB", 1));
    l.add (makeFloat (ids::ceiling, "Ceiling", linearRange (-3.f, 0.f, 0.1f), 0.f, "dB", 1));
    return l;
}

UpwardDownwardCompressorProcessor::UpwardDownwardCompressorProcessor()
    : OfxProcessor (makeBuses(), "UpwardDownwardCompressor", createLayout()), presets (apvts, "UpwardDownwardCompressor", makeFactoryPresets())
{
    registerStrings();
    const char* names[] = { ids::lowLevel, ids::lowThr, ids::highLevel, ids::highThr, ids::leveler,
                            ids::levelerSpeed, ids::gate, ids::gateThr, ids::outGain, ids::ceiling };
    for (int i = 0; i < 10; ++i)
        p[i] = apvts.getRawParameterValue (names[i]);
}

juce::AudioProcessorEditor* UpwardDownwardCompressorProcessor::createEditor() { return new UpwardDownwardCompressorEditor (*this); }

void UpwardDownwardCompressorProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    pwFast = pwSlow = 0.0;
    gLev = gUp = gDn = 0.0;
    limGain = 1.0;
}

void UpwardDownwardCompressorProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn();

    const double lowAmt = p[pLowLevel]->load() * 0.01, highAmt = p[pHighLevel]->load() * 0.01;
    const double lowThr = p[pLowThr]->load(), highThr = p[pHighThr]->load();
    const bool levelerOn = p[pLeveler]->load() > 0.5f, gateOn = p[pGate]->load() > 0.5f;
    const int speed = (int) p[pSpeed]->load();
    const double gateThr = p[pGateThr]->load();
    const double outLin = dsp::dbToGain (p[pOut]->load());
    const double ceil = dsp::dbToGain (p[pCeiling]->load());

    const double levTc = speed == kSlow ? 3000.0 : speed == kMedium ? 1000.0 : 300.0;
    const auto coef = [this] (double ms) { return 1.0 - std::exp (-1.0 / (ms * 0.001 * fs)); };
    const double cFast = coef (50.0), cSlow = coef (300.0), cLev = coef (levTc);
    const double cUpRise = coef (150.0), cUpFall = coef (20.0);
    const double cDnAtt = coef (10.0), cDnRel = coef (150.0);
    const double cLim = coef (50.0);
    const double ratio = 1.0 + 9.0 * highAmt;
    const double dnSlope = 1.0 - 1.0 / ratio;
    const double maxBoost = 24.0 * lowAmt;

    float peak[2] = { 0.f, 0.f };
    float grMax = 0.f, boostMax = 0.f;
    float* ch[2] = { buffer.getWritePointer (0), nch > 1 ? buffer.getWritePointer (1) : nullptr };

    for (int i = 0; i < n; ++i)
    {
        double x[2] = { 0.0, 0.0 };
        for (int c = 0; c < nch; ++c)
        {
            const float v = ch[c][i];
            x[c] = std::isfinite (v) ? (double) v : 0.0;
        }
        if (nch == 2 && mono)
            x[0] = x[1] = 0.5 * (x[0] + x[1]);
        if (nch == 1)
            x[1] = x[0];

        const double ms = 0.5 * (x[0] * x[0] + x[1] * x[1]);
        pwFast += (ms - pwFast) * cFast;
        pwSlow += (ms - pwSlow) * cSlow;
        pwFast = dsp::flushTiny (pwFast);
        pwSlow = dsp::flushTiny (pwSlow);
        const double lvl = dsp::powerToDb (pwFast);
        const double slowDb = dsp::powerToDb (pwSlow);

        // gate guard factor: 0 below the gate threshold, 1 six dB above it
        const double gateF = gateOn ? juce::jlimit (0.0, 1.0, (lvl - gateThr) / 6.0) : 1.0;

        // slow AGC to -18 dB RMS, +-12 dB
        double levTarget = 0.0;
        if (levelerOn && (! gateOn || slowDb > gateThr))
            levTarget = juce::jlimit (-12.0, 12.0, -18.0 - slowDb);
        gLev += (levTarget - gLev) * cLev;

        // upward compressor
        const double lvl1 = lvl + gLev;
        double upTarget = 0.0;
        if (lvl1 < lowThr)
            upTarget = juce::jmin (maxBoost, (lowThr - lvl1) * lowAmt);
        upTarget *= gateF;
        gUp += (upTarget - gUp) * (upTarget > gUp ? cUpRise : cUpFall);

        // downward compressor
        const double lvl2 = lvl1 + gUp;
        double dnTarget = 0.0;
        if (lvl2 > highThr)
            dnTarget = -(lvl2 - highThr) * dnSlope;
        gDn += (dnTarget - gDn) * (dnTarget < gDn ? cDnAtt : cDnRel);

        const double gTotal = dsp::dbToGain (gLev + gUp + gDn) * outLin;
        const double y0 = x[0] * gTotal, y1 = x[1] * gTotal;

        // peak limiter (instantaneous attack, so the ceiling is never exceeded)
        const double pk = juce::jmax (std::abs (y0), std::abs (y1));
        const double target = pk > ceil ? ceil / pk : 1.0;
        limGain = juce::jmin (target, limGain + (1.0 - limGain) * cLim);
        const double o0 = juce::jlimit (-ceil, ceil, y0 * limGain), o1 = juce::jlimit (-ceil, ceil, y1 * limGain);

        ch[0][i] = (float) o0;
        if (nch > 1)
            ch[1][i] = (float) o1;
        peak[0] = juce::jmax (peak[0], (float) std::abs (o0));
        peak[1] = juce::jmax (peak[1], (float) std::abs (o1));
        const double net = gLev + gUp;
        boostMax = juce::jmax (boostMax, (float) juce::jmax (0.0, net));
        grMax = juce::jmax (grMax, (float) juce::jmax (0.0, -gDn - dsp::gainToDb (limGain)));
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
    meters.holdMax (kMeterReduction, grMax);
    meters.holdMax (kMeterBoost, boostMax);
}
} // namespace ofx::upwarddownwardcompressor
