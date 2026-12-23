#include "SmoothCompressorProcessor.h"

#include "SmoothCompressorEditor.h"
#include "SmoothCompressorPresets.h"
#include "SmoothCompressorStrings.h"

#include <ofx/dsp/Math.h>
#include <ofx/dsp/TempoSync.h>

namespace ofx::smoothcompressor
{
juce::AudioProcessor::BusesProperties SmoothCompressorProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

SmoothCompressorProcessor::SmoothCompressorProcessor()
    : OfxProcessor (makeBuses(), "SmoothCompressor", createLayout()),
      presets (apvts, "SmoothCompressor", makeFactoryPresets())
{
    registerStrings();
    for (int i = 0; i < kNumParams; ++i)
        raw[(size_t) i] = apvts.getRawParameterValue (kIds[i]);
}

juce::AudioProcessorEditor* SmoothCompressorProcessor::createEditor()
{
    return new SmoothCompressorEditor (*this);
}

void SmoothCompressorProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    engine.prepare (sampleRate, maxBlockSize);
    setLatencySamples (engine.getLatency());
}

void SmoothCompressorProcessor::onHostReset() noexcept
{
    // engine reset: filters, envelopes, detectors, memory, gain-reduction state, smoothers
    engine.reset();
}

void SmoothCompressorProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i)
        v[i] = raw[(size_t) i]->load();

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    const bool mono = isMonoOn();
    if (mono)
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);

    const double bpm = dsp::readHostTempo (getPlayHead()).bpm;
    BlockMeters m;
    engine.process (v, l, r, n, bpm, m);

    if (mono)
        for (int i = 0; i < n; ++i)
            r[i] = l[i];

    // NaN / Inf protection: reset the DSP state and output silence for this block.
    bool ok = true;
    for (int i = 0; i < n; ++i)
        ok = ok && std::isfinite (l[i]) && std::isfinite (r[i]);
    if (! ok)
    {
        engine.reset();
        buffer.clear();
        return;
    }

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
    meters.holdMax (kMeterGr, (float) m.gr[0]);
    meters.holdMax (kMeterGr2, (float) m.gr[1]);
    meters.holdMax (kMeterGr3, (float) m.gr[2]);
}
} // namespace ofx::smoothcompressor
