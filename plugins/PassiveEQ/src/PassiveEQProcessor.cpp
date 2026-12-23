#include "PassiveEQProcessor.h"

#include "PassiveEQEditor.h"
#include "PassiveEQPresets.h"
#include "PassiveEQStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::passiveeq
{
using namespace core;

juce::AudioProcessor::BusesProperties PassiveEQProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PassiveEQProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto dial = [&l] (const char* id, const char* name, float def = 0.0f) { l.add (makeFloat (id, name, linearRange (0.0f, 10.0f, 0.1f), def, {}, 1)); };
    auto steps = [&l] (const char* id, const char* name, const std::vector<float>& list, int def) { l.add (eqkit::makeSteppedFreq (id, name, list, def)); };

    l.add (makeChoice (ids::section, "Section", { "Program", "Mid", "Both" }, kBoth));
    steps (ids::lowFreq, "Low Frequency", lowSteps(), 2);
    dial (ids::lowBoost, "Low Boost");
    dial (ids::lowAtten, "Low Attenuation");
    steps (ids::highFreq, "High Frequency", highSteps(), 4);
    dial (ids::highBoost, "High Boost");
    dial (ids::bandwidth, "Bandwidth", 5.0f);
    steps (ids::highAttenFreq, "High Attenuation Frequency", highAttenSteps(), 1);
    dial (ids::highAtten, "High Attenuation");
    steps (ids::lmFreq, "Low-Mid Frequency", lmSteps(), 2);
    dial (ids::lmPeak, "Low-Mid Peak");
    steps (ids::midFreq, "Mid Frequency", midSteps(), 5);
    dial (ids::midDip, "Mid Dip");
    steps (ids::hmFreq, "High-Mid Frequency", hmSteps(), 2);
    dial (ids::hmPeak, "High-Mid Peak");
    l.add (makeFloat (ids::tubeDrive, "Tube Drive", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::gain, "Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::inOn, "EQ In", true));
    return l;
}

PassiveEQProcessor::PassiveEQProcessor()
    : OfxProcessor (makeBuses(), "PassiveEQ", createLayout()),
      presets (apvts, "PassiveEQ", makeFactoryPresets())
{
    registerStrings();
    sectionP = get (ids::section); lowFreqP = get (ids::lowFreq); lowBoostP = get (ids::lowBoost); lowAttenP = get (ids::lowAtten);
    highFreqP = get (ids::highFreq); highBoostP = get (ids::highBoost); bandwidthP = get (ids::bandwidth);
    highAttenFreqP = get (ids::highAttenFreq); highAttenP = get (ids::highAtten); lmFreqP = get (ids::lmFreq);
    lmPeakP = get (ids::lmPeak); midFreqP = get (ids::midFreq); midDipP = get (ids::midDip); hmFreqP = get (ids::hmFreq);
    hmPeakP = get (ids::hmPeak); tubeP = get (ids::tubeDrive); gainP = get (ids::gain); inOnP = get (ids::inOn);
}

juce::AudioProcessorEditor* PassiveEQProcessor::createEditor()
{
    return new PassiveEQEditor (*this);
}

void PassiveEQProcessor::readSettings (Settings& s) const noexcept
{
    s.section = juce::jlimit (0, 2, (int) std::lround (sectionP->load()));
    s.lowFreq = lowFreqP->load(); s.lowBoost = lowBoostP->load(); s.lowAtten = lowAttenP->load();
    s.highFreq = highFreqP->load(); s.highBoost = highBoostP->load(); s.bandwidth = bandwidthP->load();
    s.highAttenFreq = highAttenFreqP->load(); s.highAtten = highAttenP->load();
    s.lmFreq = lmFreqP->load(); s.lmPeak = lmPeakP->load(); s.midFreq = midFreqP->load(); s.midDip = midDipP->load();
    s.hmFreq = hmFreqP->load(); s.hmPeak = hmPeakP->load();
}

void PassiveEQProcessor::resetDsp() noexcept
{
    for (auto& ch : stage)
        for (auto& s : ch)
            s.reset();
    sat.reset();
}

void PassiveEQProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    sampleRateValue.store (sampleRate);
    smooth = 1.0 - std::exp (-1.0 / (0.005 * sampleRate));
    for (auto& ch : stage)
        for (auto& s : ch)
            s.prepare (sampleRate);
    sat.prepare (sampleRate);
    sat.setEmphasis (0.3);
    sat.setAsymmetry (0.5);
    gainCur = dsp::dbToGain (gainP->load());
    eqMix = inOnP->load() > 0.5f ? 1.0 : 0.0;
    resetDsp();
}

void PassiveEQProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && channels == 2;
    const int work = mono ? 1 : channels;

    Settings s;
    readSettings (s);
    eqkit::Spec specs[kStages];
    makeSpecs (s, specs);
    sat.setDrive ((double) tubeP->load() * 0.01, 1.6);
    const double gainTarget = dsp::dbToGain (gainP->load());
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
            gainCur += (gainTarget - gainCur) * smooth;
            double y[2] = { 0.0, 0.0 };
            for (int c = 0; c < work; ++c)
            {
                double v = dry[c][i] + eqMix * (x[c][i] - dry[c][i]);
                v = sat.process (v, c) * gainCur;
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
} // namespace ofx::passiveeq
