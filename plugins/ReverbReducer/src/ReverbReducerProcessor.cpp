#include "ReverbReducerProcessor.h"

#include "ReverbReducerEditor.h"
#include "ReverbReducerIds.h"
#include "ReverbReducerPresets.h"
#include "ReverbReducerStrings.h"

namespace ofx::reverbreducer
{
using namespace core;

juce::AudioProcessor::BusesProperties ReverbReducerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ReverbReducerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::xoverLowMid, "Low/Mid crossover", logRange (80.0f, 1000.0f), 300.0f, "Hz", 0));
    l.add (makeFloat (ids::xoverMidHigh, "Mid/High crossover", logRange (1000.0f, 10000.0f), 3000.0f, "Hz", 0));
    static constexpr const char* names[3] = { "Low", "Mid", "High" };
    static constexpr float defReduce[3] = { 30.0f, 50.0f, 60.0f };
    for (int b = 0; b < 3; ++b)
    {
        l.add (makeFloat (ids::reduce[b], (juce::String ("Reduce ") + names[b]).toRawUTF8(),
                          linearRange (0.0f, 100.0f, 1.0f), defReduce[b], "%", 0));
        l.add (makeFloat (ids::enhance[b], (juce::String ("Enhance ") + names[b]).toRawUTF8(),
                          linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
        l.add (makeFloat (ids::bandGain[b], (juce::String ("Band gain ") + names[b]).toRawUTF8(),
                          linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    }
    l.add (makeBool (ids::reverbAuto, "Auto reverb time", true));
    l.add (makeFloat (ids::reverbTime, "Reverb time", logRange (0.2f, 6.0f), 0.8f, "s", 2));
    l.add (makeFloat (ids::smoothing, "Smoothing", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeChoice (ids::listen, "Listen", { "Output", "Reverb only", "Direct only" }, kOutput));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

ReverbReducerProcessor::ReverbReducerProcessor()
    : OfxProcessor (makeBuses(), "ReverbReducer", createLayout()),
      presets (apvts, "ReverbReducer", makeFactoryPresets())
{
    registerStrings();
    shape.prepare();
}

juce::AudioProcessorEditor* ReverbReducerProcessor::createEditor()
{
    return new ReverbReducerEditor (*this);
}

void ReverbReducerProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    order = sampleRate > 64000.0 ? 12 : 11; // about 43 ms frames at any rate
    for (auto& c : channels)
        c.prepare (order);
    shape.valid = false;
    lastGainDb = val (ids::outGain);
    setLatencySamples (channels[0].getLatencySamples());
}

void ReverbReducerProcessor::onHostReset() noexcept
{
    // Channel::reset clears the STFT, the spectral history, the direct gains and the RT60 estimator (no allocation)
    for (auto& c : channels)
        c.reset();
    lastGainDb = val (ids::outGain);
}

void ReverbReducerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && nch == 2;
    const int chans = mono ? 1 : nch;

    ShapeKey key;
    key.xoLM = val (ids::xoverLowMid);
    key.xoMH = juce::jmax ((double) val (ids::xoverMidHigh), key.xoLM);
    for (int b = 0; b < 3; ++b)
    {
        key.red[b] = val (ids::reduce[b]);
        key.enh[b] = val (ids::enhance[b]);
        key.bandDb[b] = val (ids::bandGain[b]);
    }
    shape.update (key, fs, (1 << order) / 2 + 1);

    FrameContext ctx;
    ctx.shape = &shape;
    ctx.fs = fs;
    ctx.smoothing = val (ids::smoothing) * 0.01;
    ctx.listen = (int) val (ids::listen);
    ctx.rt60 = val (ids::reverbAuto) > 0.5f ? channels[0].getRt60() : (double) val (ids::reverbTime);
    rtInUse.store (ctx.rt60);

    const double gOut = val (ids::outGain);
    float peak[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        float in[2] = { 0.0f, 0.0f };
        for (int c = 0; c < nch; ++c)
        {
            const float x = buffer.getReadPointer (c)[i];
            in[c] = std::isfinite (x) ? x : 0.0f;
        }
        float y[2] = { 0.0f, 0.0f };
        if (mono)
            y[0] = y[1] = channels[0].process (0.5f * (in[0] + in[1]), ctx);
        else
            for (int c = 0; c < chans; ++c)
                y[c] = channels[c].process (in[c], ctx);
        const double g = dsp::dbToGain (lastGainDb + (gOut - lastGainDb) * ((double) (i + 1) / n));
        for (int c = 0; c < nch; ++c)
        {
            const double o = y[c] * g;
            const float v = (float) juce::jlimit (-16.0, 16.0, std::isfinite (o) ? o : 0.0);
            buffer.getWritePointer (c)[i] = v;
            peak[c] = juce::jmax (peak[c], std::abs (v));
        }
    }
    lastGainDb = (float) gOut;
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::reverbreducer
