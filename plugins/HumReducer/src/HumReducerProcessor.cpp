#include "HumReducerProcessor.h"

#include "HumReducerEditor.h"
#include "HumReducerIds.h"
#include "HumReducerPresets.h"
#include "HumReducerStrings.h"

namespace ofx::humreducer
{
using namespace core;

juce::AudioProcessor::BusesProperties HumReducerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout HumReducerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::frequency, "Frequency", linearRange (40.0f, 70.0f, 0.01f), 50.0f, "Hz", 2));
    l.add (makeBool (ids::autoFreq, "Auto frequency", false));
    l.add (makeFloat (ids::harmonics, "Harmonics", linearRange (1.0f, 16.0f, 1.0f), 8.0f, "", 0));
    for (int k = 0; k < 8; ++k)
        l.add (makeFloat (ids::gain[k], ("Notch depth " + juce::String (k + 1)).toRawUTF8(),
                          linearRange (-60.0f, 0.0f, 0.5f), -50.0f, "dB", 1));
    l.add (makeFloat (ids::slope, "Depth slope", linearRange (-6.0f, 6.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::q, "Q", linearRange (2.0f, 40.0f, 0.1f), 10.0f, "", 1));
    l.add (makeBool (ids::includeEven, "Include even harmonics", true));
    l.add (makeChoice (ids::filterType, "Filter type", { "Notch comb", "Adaptive" }, kNotchComb));
    l.add (makeBool (ids::hpfOn, "High-pass", false));
    l.add (makeFloat (ids::hpfFreq, "High-pass frequency", logRange (20.0f, 120.0f), 40.0f, "Hz", 0));
    l.add (makeChoice (ids::hpfSlope, "High-pass slope", { "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1));
    l.add (makeFloat (ids::sensitivity, "Sensitivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeBool (ids::testTone, "Test tone", false));
    l.add (makeBool (ids::listen, "Listen to removed", false));
    l.add (makeFloat (ids::inGain, "Input gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

HumReducerProcessor::HumReducerProcessor()
    : OfxProcessor (makeBuses(), "HumReducer", createLayout()),
      presets (apvts, "HumReducer", makeFactoryPresets())
{
    registerStrings();
    frequency = apvts.getRawParameterValue (ids::frequency);
    autoFreq = apvts.getRawParameterValue (ids::autoFreq);
    harmonics = apvts.getRawParameterValue (ids::harmonics);
    for (int k = 0; k < 8; ++k)
        gain[k] = apvts.getRawParameterValue (ids::gain[k]);
    slope = apvts.getRawParameterValue (ids::slope);
    q = apvts.getRawParameterValue (ids::q);
    even = apvts.getRawParameterValue (ids::includeEven);
    type = apvts.getRawParameterValue (ids::filterType);
    hpfOn = apvts.getRawParameterValue (ids::hpfOn);
    hpfFreq = apvts.getRawParameterValue (ids::hpfFreq);
    hpfSlope = apvts.getRawParameterValue (ids::hpfSlope);
    sens = apvts.getRawParameterValue (ids::sensitivity);
    tone = apvts.getRawParameterValue (ids::testTone);
    listen = apvts.getRawParameterValue (ids::listen);
    inGain = apvts.getRawParameterValue (ids::inGain);
    outGain = apvts.getRawParameterValue (ids::outGain);
}

juce::AudioProcessorEditor* HumReducerProcessor::createEditor()
{
    return new HumReducerEditor (*this);
}

void HumReducerProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    for (auto& c : channels)
        c.prepare (sampleRate);
    tracker.prepare (sampleRate);
    f0 = frequency->load();
    lastInDb = inGain->load();
    lastOutDb = outGain->load();
}

void HumReducerProcessor::onHostReset() noexcept
{
    // Notch / high-pass states, adaptive weights and phasors, mains tracker window; gains restart at their targets.
    for (auto& c : channels)
        c.reset();
    tracker.reset();
    f0 = frequency->load();
    lastInDb = inGain->load();
    lastOutDb = outGain->load();
}

void HumReducerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && nch == 2;

    // Mains tracking runs on the mono sum of the raw input.
    const bool autoOn = autoFreq->load() > 0.5f;
    if (autoOn)
    {
        const double sv = (double) sens->load() * 0.01;
        for (int i = 0; i < n; ++i)
        {
            double s = 0.0;
            for (int c = 0; c < nch; ++c)
                s += (double) buffer.getReadPointer (c)[i];
            tracker.push (std::isfinite (s) ? s / nch : 0.0, sv);
        }
    }
    const double target = (autoOn && tracker.getEstimate() > 0.0) ? tracker.getEstimate() : (double) frequency->load();
    if (autoOn)
        f0 += (target - f0) * (1.0 - std::exp (-(double) n / (0.3 * fs)));
    else
        f0 = target;

    HumSettings s;
    s.f0 = f0;
    s.harmonics = (int) harmonics->load();
    s.includeEven = even->load() > 0.5f;
    s.adaptive = (int) type->load() == kAdaptive;
    s.q = q->load();
    for (int k = 0; k < kMaxHarm; ++k)
    {
        const double g8 = (double) gain[7]->load();
        s.depthDb[k] = k < 8 ? (double) gain[k]->load() : juce::jlimit (-60.0, 0.0, g8 + (double) slope->load() * (k - 7));
    }
    s.hpfOn = hpfOn->load() > 0.5f;
    s.hpfFreq = hpfFreq->load();
    s.hpfSlope = (int) hpfSlope->load();
    for (int c = 0; c < (mono ? 1 : nch); ++c)
        channels[c].configure (s);

    const double inDb = inGain->load(), outDb = outGain->load();
    const bool toneOn = tone->load() > 0.5f, listenOn = listen->load() > 0.5f;
    float peak = 0.0f, removedPeak = 0.0f;
    const int chans = mono ? 1 : nch;
    for (int c = 0; c < chans; ++c)
    {
        auto* d = buffer.getWritePointer (c);
        const float* other = mono ? buffer.getReadPointer (1) : nullptr;
        for (int i = 0; i < n; ++i)
        {
            const double u = (double) i / n;
            const double gi = dsp::dbToGain (lastInDb + (inDb - lastInDb) * u);
            const double go = dsp::dbToGain (lastOutDb + (outDb - lastOutDb) * u);
            double x = (double) d[i];
            if (mono)
                x = 0.5 * (x + (double) other[i]);
            if (! std::isfinite (x))
                x = 0.0;
            double pre = 0.0;
            const double y = channels[c].process (x * gi, toneOn, pre);
            const double o = (listenOn ? pre - y : y) * go;
            d[i] = (float) juce::jlimit (-16.0, 16.0, std::isfinite (o) ? o : 0.0);
            peak = juce::jmax (peak, std::abs (d[i]));
            removedPeak = juce::jmax (removedPeak, (float) std::abs ((pre - y) * go));
        }
    }
    lastInDb = inDb;
    lastOutDb = outDb;
    if (mono)
        juce::FloatVectorOperations::copy (buffer.getWritePointer (1), buffer.getReadPointer (0), n);
    meters.holdMax (kMeterOut, (float) dsp::gainToDb (peak));
    meters.holdMax (kMeterRemoved, (float) dsp::gainToDb (removedPeak));
}
} // namespace ofx::humreducer
