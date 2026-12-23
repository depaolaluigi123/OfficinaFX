#include "PlosiveReducerProcessor.h"

#include "PlosiveReducerEditor.h"
#include "PlosiveReducerIds.h"
#include "PlosiveReducerPresets.h"
#include "PlosiveReducerStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::plosivereducer
{
using namespace core;

namespace
{
    constexpr double kLimit = 32.0;     // output clamp (+30 dBFS)
    constexpr double kInputLimit = 1.0e3;
    constexpr double kSmoothSeconds = 0.020;
    constexpr double kMonitorSeconds = 0.010;
} // namespace

juce::AudioProcessor::BusesProperties PlosiveReducerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PlosiveReducerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::sensitivity, "Sensitivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::reduction, "Reduction", linearRange (0.0f, 30.0f, 0.1f), 18.0f, "dB", 1));
    l.add (makeFloat (ids::frequency, "Frequency", logRange (60.0f, 300.0f), 150.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    l.add (makeFloat (ids::recovery, "Recovery", linearRange (20.0f, 300.0f, 1.0f), 80.0f, {}, 0,
                      [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    l.add (makeChoice (ids::monitor, "Monitor", { "Result", "Removed" }, kMonitorResult));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

PlosiveReducerProcessor::PlosiveReducerProcessor()
    : OfxProcessor (makeBuses(), "PlosiveReducer", createLayout()),
      presets (apvts, "PlosiveReducer", makeFactoryPresets())
{
    registerStrings();
    pSensitivity = apvts.getRawParameterValue (ids::sensitivity);
    pReduction = apvts.getRawParameterValue (ids::reduction);
    pFrequency = apvts.getRawParameterValue (ids::frequency);
    pRecovery = apvts.getRawParameterValue (ids::recovery);
    pMonitor = apvts.getRawParameterValue (ids::monitor);
    pOutGain = apvts.getRawParameterValue (ids::outGain);
}

juce::AudioProcessorEditor* PlosiveReducerProcessor::createEditor()
{
    return new PlosiveReducerEditor (*this);
}

EngineParams PlosiveReducerProcessor::readParams() const noexcept
{
    EngineParams p;
    p.sensitivity = (double) pSensitivity->load();
    p.reductionDb = (double) pReduction->load();
    p.frequency = (double) pFrequency->load();
    p.recoveryMs = (double) pRecovery->load();
    return p;
}

void PlosiveReducerProcessor::prepareDsp (double sampleRate, int)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate);
    sOut.reset (sampleRate, kSmoothSeconds);
    sMonitor.reset (sampleRate, kMonitorSeconds);
    sOut.setCurrentAndTargetValue (dsp::dbToGain ((double) pOutGain->load()));
    sMonitor.setCurrentAndTargetValue (pMonitor->load() > 0.5f ? 1.0 : 0.0);
    setLatencySamples (engine.latency());
}

void PlosiveReducerProcessor::onHostReset() noexcept
{
    // rings, box filters, detectors, gain history (engine), output / monitor smoothers snapped to target
    engine.setParams (readParams());
    engine.reset();
    sOut.setCurrentAndTargetValue (dsp::dbToGain ((double) pOutGain->load()));
    sMonitor.setCurrentAndTargetValue (pMonitor->load() > 0.5f ? 1.0 : 0.0);
}

void PlosiveReducerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    engine.setParams (readParams());
    sOut.setTargetValue (dsp::dbToGain ((double) pOutGain->load()));
    sMonitor.setTargetValue (pMonitor->load() > 0.5f ? 1.0 : 0.0);
    const bool mono = isMonoOn();

    double peakIn[2] = { 0.0, 0.0 }, peakOut[2] = { 0.0, 0.0 };
    double lowDb = -200.0, redDb = 0.0;
    bool thump = false;
    EngineFrame f;

    for (int i = 0; i < n; ++i)
    {
        double a = (double) left[i], b = (double) right[i];
        a = std::isfinite (a) ? std::clamp (a, -kInputLimit, kInputLimit) : 0.0;
        b = std::isfinite (b) ? std::clamp (b, -kInputLimit, kInputLimit) : 0.0;
        if (mono)
            a = b = 0.5 * (a + b);
        peakIn[0] = std::max (peakIn[0], std::abs (a));
        peakIn[1] = std::max (peakIn[1], std::abs (b));

        engine.process (a, b, f);

        const double go = sOut.getNextValue();
        const double m = sMonitor.getNextValue();
        double o[2];
        for (int c = 0; c < 2; ++c)
        {
            const double removed = f.gain == 1.0 ? 0.0 : (1.0 - f.gain) * f.low[c];
            const double result = f.gain == 1.0 ? f.xd[c] : f.xd[c] - removed;
            const double mixed = m == 0.0 ? result : (m == 1.0 ? removed : result + m * (removed - result));
            const double y = mixed * go;
            o[c] = std::isfinite (y) ? std::clamp (y, -kLimit, kLimit) : 0.0;
        }
        left[i] = (float) o[0];
        right[i] = (float) o[1];
        peakOut[0] = std::max (peakOut[0], std::abs (o[0]));
        peakOut[1] = std::max (peakOut[1], std::abs (o[1]));
        lowDb = std::max (lowDb, f.lowLevelDb);
        redDb = std::max (redDb, f.reductionDb);
        thump = thump || f.active;
    }

    if (! engine.healthy())
        engine.reset();

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
    meters.holdMax (kMeterLow, (float) lowDb);
    meters.holdMax (kMeterReduction, (float) redDb);
    if (thump)
        meters.holdMax (kMeterThump, 1.0f);
}
} // namespace ofx::plosivereducer
