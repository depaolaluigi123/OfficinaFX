#include "ClippingRepairProcessor.h"

#include "ClippingRepairEditor.h"
#include "ClippingRepairIds.h"
#include "ClippingRepairPresets.h"
#include "ClippingRepairStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::clippingrepair
{
using namespace core;

namespace
{
    const char* const kIds[5] = { ids::threshold, ids::quality, ids::strength, ids::outGain, ids::monitor };
    constexpr float kLimit = 32.0f; // safety bound (+30 dBFS)
} // namespace

juce::AudioProcessor::BusesProperties ClippingRepairProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ClippingRepairProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::threshold, "Threshold", linearRange ((float) kMinThresholdDb, (float) kMaxThresholdDb, 0.1f), -0.3f, "dB", 1));
    l.add (makeChoice (ids::quality, "Quality", { "Fast", "Normal", "High" }, 1));
    l.add (makeFloat (ids::strength, "Strength", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeChoice (ids::monitor, "Monitor", { "Result", "Added only" }, 0));
    return l;
}

ClippingRepairProcessor::ClippingRepairProcessor()
    : OfxProcessor (makeBuses(), "ClippingRepair", createLayout()),
      presets (apvts, "ClippingRepair", makeFactoryPresets())
{
    registerStrings();
    for (int i = 0; i < kNumP; ++i)
        p[i] = apvts.getRawParameterValue (kIds[i]);
}

juce::AudioProcessorEditor* ClippingRepairProcessor::createEditor()
{
    return new ClippingRepairEditor (*this);
}

Params ClippingRepairProcessor::readParams() const
{
    Params q;
    q.thresholdDb = (double) p[kThreshold]->load();
    q.quality = (int) std::lround (p[kQuality]->load());
    q.strength = (double) p[kStrength]->load() * 0.01;
    q.outGainDb = (double) p[kOutGain]->load();
    q.addedOnly = p[kMonitor]->load() > 0.5f;
    return q;
}

void ClippingRepairProcessor::prepareDsp (double sampleRate, int)
{
    sampleRateHz = sampleRate;
    engine.prepare (sampleRate);
    engine.snap (readParams());
    setLatencySamples (engine.getLatency());
    statFlagged = statTotal = 0.0;
}

void ClippingRepairProcessor::onHostReset() noexcept
{
    // rings, overlap-add, frames in flight and stats; the level histogram is kept (GUI data)
    engine.reset();
    engine.snap (readParams());
    statFlagged = statTotal = 0.0;
}

void ClippingRepairProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    if (nch < 1 || n < 1)
        return;
    float* l = buffer.getWritePointer (0);
    float* r = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    const bool mono = isMonoOn() && r != nullptr;

    float inPeak[2] = { 0.0f, 0.0f };
    for (int c = 0; c < nch; ++c)
    {
        float* d = c == 0 ? l : r;
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            x = std::isfinite (x) ? juce::jlimit (-kLimit, kLimit, x) : 0.0f;
            d[i] = x;
            inPeak[c] = juce::jmax (inPeak[c], std::abs (x));
        }
    }
    if (mono)
        for (int i = 0; i < n; ++i)
            l[i] = 0.5f * (l[i] + r[i]);

    engine.process (l, mono ? nullptr : r, n, readParams());

    float outPeak[2] = { 0.0f, 0.0f };
    if (mono)
        juce::FloatVectorOperations::copy (r, l, n);
    for (int c = 0; c < nch; ++c)
    {
        const float* d = c == 0 ? l : r;
        for (int i = 0; i < n; ++i)
            outPeak[c] = juce::jmax (outPeak[c], std::abs (d[i]));
    }

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeak[0]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeak[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (nch > 1 ? inPeak[1] : inPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (nch > 1 ? outPeak[1] : outPeak[0]));

    const auto s = engine.takeStats();
    if (s.flagged > 0)
        meters.holdMax (kMeterBoost, (float) s.maxBoostDb);
    statFlagged += (double) s.flagged;
    statTotal += (double) s.total;
    if (statTotal >= 0.1 * sampleRateHz * (mono || nch == 1 ? 1.0 : 2.0)) // about 100 ms of signal
    {
        repairedPercent.store ((float) (100.0 * statFlagged / statTotal), std::memory_order_relaxed);
        publishCount.fetch_add (1u, std::memory_order_relaxed);
        statFlagged = statTotal = 0.0;
    }
}
} // namespace ofx::clippingrepair
