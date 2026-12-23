#include "ProportionalEQProcessor.h"

#include "ProportionalEQEditor.h"
#include "ProportionalEQPresets.h"
#include "ProportionalEQStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::proportionaleq
{
using namespace core;

juce::AudioProcessor::BusesProperties ProportionalEQProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ProportionalEQProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::layout, "Layout", { "3-Band", "4-Band", "10-Band" }, kThreeBand));
    l.add (makeBool (ids::stepped, "Stepped Gains", true));
    l.add (makeBool (ids::bandLimit, "Band Limit", false));
    l.add (makeBool (ids::polarity, "Polarity", false));
    l.add (makeFloat (ids::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::inOn, "EQ In", true));

    auto gain = [&l] (const char* id, const char* name) { l.add (makeFloat (id, name, linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "dB", 1)); };
    l.add (eqkit::makeSteppedFreq (ids::lf3Freq, "3B Low Frequency", stepList (0, 0), 1));
    gain (ids::lf3Gain, "3B Low Gain");
    l.add (makeBool (ids::lf3Peak, "3B Low Peak", false));
    l.add (eqkit::makeSteppedFreq (ids::mf3Freq, "3B Mid Frequency", stepList (0, 1), 3));
    gain (ids::mf3Gain, "3B Mid Gain");
    l.add (eqkit::makeSteppedFreq (ids::hf3Freq, "3B High Frequency", stepList (0, 2), 1));
    gain (ids::hf3Gain, "3B High Gain");
    l.add (makeBool (ids::hf3Peak, "3B High Peak", false));

    l.add (eqkit::makeSteppedFreq (ids::lf4Freq, "4B Low Frequency", stepList (1, 0), 3));
    gain (ids::lf4Gain, "4B Low Gain");
    l.add (makeBool (ids::lf4Peak, "4B Low Peak", false));
    l.add (eqkit::makeSteppedFreq (ids::lmf4Freq, "4B Low-Mid Frequency", stepList (1, 1), 3));
    gain (ids::lmf4Gain, "4B Low-Mid Gain");
    l.add (eqkit::makeSteppedFreq (ids::hmf4Freq, "4B High-Mid Frequency", stepList (1, 2), 3));
    gain (ids::hmf4Gain, "4B High-Mid Gain");
    l.add (eqkit::makeSteppedFreq (ids::hf4Freq, "4B High Frequency", stepList (1, 3), 2));
    gain (ids::hf4Gain, "4B High Gain");
    l.add (makeBool (ids::hf4Peak, "4B High Peak", false));

    for (int i = 0; i < 10; ++i)
        gain (ids::gr[i], (juce::String ("Graphic ") + juce::String (kGraphicHz[i], 0) + " Hz").toRawUTF8());
    return l;
}

ProportionalEQProcessor::ProportionalEQProcessor()
    : OfxProcessor (makeBuses(), "ProportionalEQ", createLayout()),
      presets (apvts, "ProportionalEQ", makeFactoryPresets())
{
    registerStrings();
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    layoutP = get (ids::layout);
    steppedP = get (ids::stepped);
    limitP = get (ids::bandLimit);
    polarityP = get (ids::polarity);
    analogP = get (ids::analog);
    outP = get (ids::outGain);
    inOnP = get (ids::inOn);
    const char* f3[3] = { ids::lf3Freq, ids::mf3Freq, ids::hf3Freq };
    const char* g3[3] = { ids::lf3Gain, ids::mf3Gain, ids::hf3Gain };
    const char* f4[4] = { ids::lf4Freq, ids::lmf4Freq, ids::hmf4Freq, ids::hf4Freq };
    const char* g4[4] = { ids::lf4Gain, ids::lmf4Gain, ids::hmf4Gain, ids::hf4Gain };
    for (int b = 0; b < 3; ++b) { idxP[0][b] = get (f3[b]); gainP[0][b] = get (g3[b]); }
    for (int b = 0; b < 4; ++b) { idxP[1][b] = get (f4[b]); gainP[1][b] = get (g4[b]); }
    peakP[0][0] = get (ids::lf3Peak);
    peakP[0][2] = get (ids::hf3Peak);
    peakP[1][0] = get (ids::lf4Peak);
    peakP[1][3] = get (ids::hf4Peak);
    for (int i = 0; i < 10; ++i)
        grP[i] = get (ids::gr[i]);
}

juce::AudioProcessorEditor* ProportionalEQProcessor::createEditor()
{
    return new ProportionalEQEditor (*this);
}

void ProportionalEQProcessor::readSettings (Settings& s) const noexcept
{
    s.layout = juce::jlimit (0, 2, (int) std::lround (layoutP->load()));
    s.stepped = steppedP->load() > 0.5f;
    s.bandLimit = limitP->load() > 0.5f;
    if (s.layout != kGraphic)
    {
        const int set = s.layout == kThreeBand ? 0 : 1;
        for (int b = 0; b < (set == 0 ? 3 : 4); ++b)
        {
            s.idx[b] = idxP[set][b]->load();
            s.gain[b] = gainP[set][b]->load();
            s.peak[b] = peakP[set][b] != nullptr && peakP[set][b]->load() > 0.5f;
        }
    }
    else
        for (int i = 0; i < 10; ++i)
            s.graphic[i] = grP[i]->load();
}

void ProportionalEQProcessor::resetDsp() noexcept
{
    for (auto& ch : stage)
        for (auto& s : ch)
            s.reset();
    sat.reset();
}

void ProportionalEQProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    outSmooth = 1.0 - std::exp (-1.0 / (0.005 * sampleRate));
    sampleRateValue.store (sampleRate);
    for (auto& ch : stage)
        for (auto& s : ch)
            s.prepare (sampleRate);
    sat.prepare (sampleRate);
    sat.setEmphasis (0.25);
    outCur = dsp::dbToGain (outP->load()) * (polarityP->load() > 0.5f ? -1.0 : 1.0);
    eqMix = inOnP->load() > 0.5f ? 1.0 : 0.0;
    resetDsp();
}

void ProportionalEQProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && channels == 2;
    const int work = mono ? 1 : channels;

    Settings s;
    readSettings (s);
    eqkit::Spec specs[kStages];
    makeSpecs (s, specs);
    sat.setDrive ((double) analogP->load() * 0.01);
    const double outTarget = dsp::dbToGain (outP->load()) * (polarityP->load() > 0.5f ? -1.0 : 1.0);
    const double mixTarget = inOnP->load() > 0.5f ? 1.0 : 0.0;

    float peak[2] = { 0.0f, 0.0f };
    double x[2][kChunk], dry[2][kChunk];
    bool bad = false;
    for (int pos = 0; pos < n; pos += kChunk)
    {
        const int m = juce::jmin (kChunk, n - pos);
        for (int i = 0; i < m; ++i)
        {
            double l = buffer.getSample (0, pos + i), r = channels > 1 ? (double) buffer.getSample (1, pos + i) : l;
            if (! std::isfinite (l)) l = 0.0;
            if (! std::isfinite (r)) r = 0.0;
            if (mono)
                x[0][i] = 0.5 * (l + r);
            else
            {
                x[0][i] = l;
                x[1][i] = r;
            }
        }
        for (int c = 0; c < work; ++c)
        {
            std::copy (x[c], x[c] + m, dry[c]);
            for (int k = 0; k < kStages; ++k)
            {
                stage[c][k].setTarget (specs[k]);
                stage[c][k].advance (m);
                stage[c][k].process (x[c], m);
            }
        }
        const double mixStep = (mixTarget - eqMix) / (double) m;
        for (int i = 0; i < m; ++i)
        {
            eqMix += mixStep;
            outCur += (outTarget - outCur) * outSmooth;
            double y[2] = { 0.0, 0.0 };
            for (int c = 0; c < work; ++c)
            {
                double v = dry[c][i] + eqMix * (x[c][i] - dry[c][i]);
                v = sat.process (v, c) * outCur;
                y[c] = eqkit::softBound (v);
                if (! std::isfinite (y[c]))
                    bad = true;
            }
            if (mono)
                y[1] = y[0];
            for (int c = 0; c < channels; ++c)
            {
                buffer.setSample (c, pos + i, (float) y[c]);
                peak[c] = juce::jmax (peak[c], std::abs ((float) y[c]));
            }
        }
    }
    if (bad)
    {
        resetDsp();
        buffer.clear();
        return;
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::proportionaleq
