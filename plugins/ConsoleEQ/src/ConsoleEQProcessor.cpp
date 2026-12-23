#include "ConsoleEQProcessor.h"

#include "ConsoleEQEditor.h"
#include "ConsoleEQPresets.h"
#include "ConsoleEQStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::consoleeq
{
using namespace core;

namespace
{
    juce::String formatHpf (float v) { return hpfIsOff (v) ? juce::String ("Off") : formatFrequency (v); }
    juce::String formatLpf (float v) { return lpfIsOff (v) ? juce::String ("Off") : formatFrequency (v); }
    float parseHpf (const juce::String& t) { return t.trim().equalsIgnoreCase ("off") ? kHpfMin : parseFrequency (t); }
    float parseLpf (const juce::String& t) { return t.trim().equalsIgnoreCase ("off") ? kLpfMax : parseFrequency (t); }
} // namespace

juce::AudioProcessor::BusesProperties ConsoleEQProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ConsoleEQProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto freq = [&l] (const char* id, const char* name, float lo, float hi, float def)
    { l.add (makeFloat (id, name, logRange (lo, hi), def, {}, 0, [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); })); };
    auto gain = [&l] (const char* id, const char* name) { l.add (makeFloat (id, name, linearRange (-16.0f, 16.0f, 0.1f), 0.0f, "dB", 1)); };

    l.add (makeChoice (ids::flavour, "Flavour", { "Gain-dependent Q", "Constant Q" }, kGainDependentQ));
    l.add (makeFloat (ids::hpf, "High-pass", logRange (kHpfMin, kHpfMax), kHpfMin, {}, 0, [] (float v, int) { return formatHpf (v); }, parseHpf));
    l.add (makeFloat (ids::lpf, "Low-pass", logRange (kLpfMin, kLpfMax), kLpfMax, {}, 0, [] (float v, int) { return formatLpf (v); }, parseLpf));
    gain (ids::lfGain, "LF Gain");
    freq (ids::lfFreq, "LF Frequency", 30.0f, 450.0f, 100.0f);
    l.add (makeBool (ids::lfBell, "LF Bell", false));
    gain (ids::lmfGain, "LMF Gain");
    freq (ids::lmfFreq, "LMF Frequency", 200.0f, 2500.0f, 800.0f);
    l.add (makeFloat (ids::lmfQ, "LMF Q", logRange (0.5f, 3.0f), 1.0f, {}, 2));
    l.add (makeBool (ids::lmfDiv3, "LMF /3", false));
    gain (ids::hmfGain, "HMF Gain");
    freq (ids::hmfFreq, "HMF Frequency", 600.0f, 7000.0f, 3000.0f);
    l.add (makeFloat (ids::hmfQ, "HMF Q", logRange (0.5f, 3.0f), 1.0f, {}, 2));
    l.add (makeBool (ids::hmfMul3, "HMF x3", false));
    gain (ids::hfGain, "HF Gain");
    freq (ids::hfFreq, "HF Frequency", 1500.0f, 16000.0f, 8000.0f);
    l.add (makeBool (ids::hfBell, "HF Bell", false));
    l.add (makeBool (ids::eqIn, "EQ In", true));
    l.add (makeBool (ids::phaseRev, "Phase Reverse", false));
    l.add (makeFloat (ids::outGain, "Output Gain", linearRange (-20.0f, 20.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    return l;
}

ConsoleEQProcessor::ConsoleEQProcessor()
    : OfxProcessor (makeBuses(), "ConsoleEQ", createLayout()),
      presets (apvts, "ConsoleEQ", makeFactoryPresets())
{
    registerStrings();
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    flavourP = get (ids::flavour); hpfP = get (ids::hpf); lpfP = get (ids::lpf);
    lfGainP = get (ids::lfGain); lfFreqP = get (ids::lfFreq); lfBellP = get (ids::lfBell);
    lmfGainP = get (ids::lmfGain); lmfFreqP = get (ids::lmfFreq); lmfQP = get (ids::lmfQ); lmfDivP = get (ids::lmfDiv3);
    hmfGainP = get (ids::hmfGain); hmfFreqP = get (ids::hmfFreq); hmfQP = get (ids::hmfQ); hmfMulP = get (ids::hmfMul3);
    hfGainP = get (ids::hfGain); hfFreqP = get (ids::hfFreq); hfBellP = get (ids::hfBell);
    eqInP = get (ids::eqIn); phaseP = get (ids::phaseRev); outP = get (ids::outGain); analogP = get (ids::analog);
}

juce::AudioProcessorEditor* ConsoleEQProcessor::createEditor()
{
    return new ConsoleEQEditor (*this);
}

void ConsoleEQProcessor::readSettings (Settings& s) const noexcept
{
    s.flavour = flavourP->load() > 0.5f ? kConstantQ : kGainDependentQ;
    s.hpf = hpfP->load();
    s.lpf = lpfP->load();
    s.lfGain = lfGainP->load(); s.lfFreq = lfFreqP->load(); s.lfBell = lfBellP->load() > 0.5f;
    s.lmfGain = lmfGainP->load(); s.lmfFreq = lmfFreqP->load(); s.lmfQ = lmfQP->load(); s.lmfDiv3 = lmfDivP->load() > 0.5f;
    s.hmfGain = hmfGainP->load(); s.hmfFreq = hmfFreqP->load(); s.hmfQ = hmfQP->load(); s.hmfMul3 = hmfMulP->load() > 0.5f;
    s.hfGain = hfGainP->load(); s.hfFreq = hfFreqP->load(); s.hfBell = hfBellP->load() > 0.5f;
}

void ConsoleEQProcessor::resetDsp() noexcept
{
    for (auto& ch : stage)
        for (auto& s : ch)
            s.reset();
    sat.reset();
}

void ConsoleEQProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    sampleRateValue.store (sampleRate);
    outSmooth = 1.0 - std::exp (-1.0 / (0.005 * sampleRate));
    for (auto& ch : stage)
        for (auto& s : ch)
            s.prepare (sampleRate);
    sat.prepare (sampleRate);
    sat.setEmphasis (0.15);
    outCur = dsp::dbToGain (outP->load()) * (phaseP->load() > 0.5f ? -1.0 : 1.0);
    eqMix = eqInP->load() > 0.5f ? 1.0 : 0.0;
    resetDsp();
}

void ConsoleEQProcessor::processDsp (juce::AudioBuffer<float>& buffer)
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
    const double outTarget = dsp::dbToGain (outP->load()) * (phaseP->load() > 0.5f ? -1.0 : 1.0);
    const double mixTarget = eqInP->load() > 0.5f ? 1.0 : 0.0;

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
            for (int k = 0; k < kStages; ++k)
            {
                if (k == kFilterStages)
                    std::copy (x[c], x[c] + m, dry[c]);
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
} // namespace ofx::consoleeq
