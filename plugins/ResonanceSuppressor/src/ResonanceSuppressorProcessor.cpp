#include "ResonanceSuppressorProcessor.h"

#include "ResonanceSuppressorEditor.h"
#include "ResonanceSuppressorPresets.h"
#include "ResonanceSuppressorStrings.h"

namespace ofx::resonancesuppressor
{
using namespace core;

juce::AudioProcessor::BusesProperties ResonanceSuppressorProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanceSuppressorProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::depth, "Depth", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::sharpness, "Sharpness", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::selectivity, "Selectivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeBool (ids::notes, "Protect notes", true));
    l.add (makeFloat (ids::attack, "Attack", logRange (1.0f, 200.0f), 15.0f, "ms", 1, [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    l.add (makeFloat (ids::release, "Release", logRange (10.0f, 1000.0f), 120.0f, "ms", 0, [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    l.add (makeFloat (ids::lowFreq, "Low frequency", logRange (20.0f, 2000.0f), 100.0f, "Hz", 0,
                      [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    l.add (makeFloat (ids::highFreq, "High frequency", logRange (1000.0f, 20000.0f), 16000.0f, "Hz", 0,
                      [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    l.add (makeFloat (ids::link, "Stereo link", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeChoice (ids::monitor, "Output monitor", { "Result", "Removed" }, 0));
    l.add (makeFloat (ids::mix, "Mix", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

ResonanceSuppressorProcessor::ResonanceSuppressorProcessor()
    : OfxProcessor (makeBuses(), "ResonanceSuppressor", createLayout()),
      presets (apvts, "ResonanceSuppressor", makeFactoryPresets())
{
    registerStrings();
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    depthPtr = raw (ids::depth);
    sharpPtr = raw (ids::sharpness);
    selPtr = raw (ids::selectivity);
    notesPtr = raw (ids::notes);
    attPtr = raw (ids::attack);
    relPtr = raw (ids::release);
    lowPtr = raw (ids::lowFreq);
    highPtr = raw (ids::highFreq);
    linkPtr = raw (ids::link);
    monPtr = raw (ids::monitor);
    mixPtr = raw (ids::mix);
    gainPtr = raw (ids::outGain);
    setLatencySamples (latency); // the exact value for the sample rate is set in prepareDsp()
}

juce::AudioProcessorEditor* ResonanceSuppressorProcessor::createEditor()
{
    return new ResonanceSuppressorEditor (*this);
}

Settings ResonanceSuppressorProcessor::readSettings() const noexcept
{
    Settings s;
    s.depth = 0.01 * depthPtr->load();
    s.sharpness = 0.01 * sharpPtr->load();
    s.selectivity = 0.01 * selPtr->load();
    s.notes = notesPtr->load() > 0.5f ? 1.0 : 0.0;
    s.attackMs = attPtr->load();
    s.releaseMs = relPtr->load();
    s.lowHz = lowPtr->load();
    s.highHz = std::max ((double) highPtr->load(), 1.2 * (double) lowPtr->load()); // never a zone upside down
    s.link = 0.01 * linkPtr->load();
    return s;
}

void ResonanceSuppressorProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    engine.prepare (fs);
    engine.setAnalyzer (&analyzer);
    latency = engine.getLatencySamples();
    const int size = juce::nextPowerOfTwo (latency + 1);
    historyMask = size - 1;
    historyPos = 0;
    for (auto& h : history)
        h.assign ((size_t) size, 0.0f);

    for (auto* s : { &mixSmooth, &gainSmooth, &monitorSmooth })
        s->prepare (fs, 20.0);
    mixSmooth.setCurrent (0.01 * (double) mixPtr->load());
    gainSmooth.setCurrent (dsp::dbToGain ((double) gainPtr->load()));
    monitorSmooth.setCurrent (monPtr->load() > 0.5f ? 1.0 : 0.0);
    setLatencySamples (latency);
}

void ResonanceSuppressorProcessor::onHostReset() noexcept
{
    engine.reset();
    historyPos = 0;
    for (auto& h : history)
        std::fill (h.begin(), h.end(), 0.0f);
    for (auto* s : { &mixSmooth, &gainSmooth, &monitorSmooth })
        s->setCurrent (s->getTarget()); // no ramp from the old position
}

void ResonanceSuppressorProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;
    float* out[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
    const bool mono = isMonoOn();
    const Settings s = readSettings();
    mixSmooth.setTarget (0.01 * (double) mixPtr->load());
    gainSmooth.setTarget (dsp::dbToGain ((double) gainPtr->load()));
    monitorSmooth.setTarget (monPtr->load() > 0.5f ? 1.0 : 0.0);

    float inPeak[2] = {}, outPeak[2] = {};
    bool bad = false;
    for (int i = 0; i < n; ++i)
    {
        float in[2] = { out[0][i], out[1][i] };
        for (auto& x : in)
            x = std::isfinite (x) ? juce::jlimit (-1.0e4f, 1.0e4f, x) : 0.0f;
        if (mono)
            in[0] = in[1] = 0.5f * (in[0] + in[1]);
        inPeak[0] = juce::jmax (inPeak[0], std::abs (in[0]));
        inPeak[1] = juce::jmax (inPeak[1], std::abs (in[1]));

        historyPos = (historyPos + 1) & historyMask;
        float dry[2];
        for (int c = 0; c < 2; ++c)
        {
            history[c][(size_t) historyPos] = in[c];
            dry[c] = history[c][(size_t) ((historyPos - latency) & historyMask)];
        }
        float wet[2];
        engine.process (in[0], in[1], wet[0], wet[1], s);
        if (! std::isfinite (wet[0]) || ! std::isfinite (wet[1]))
        {
            bad = true;
            wet[0] = wet[1] = 0.0f;
        }

        const double mix = mixSmooth.next(), gain = gainSmooth.next(), monitor = monitorSmooth.next();
        for (int c = 0; c < 2; ++c)
        {
            const double result = (double) dry[c] * (1.0 - mix) + (double) wet[c] * mix;
            const double removed = (double) dry[c] - result;
            const double y = (result * (1.0 - monitor) + removed * monitor) * gain;
            out[c][i] = std::isfinite (y) ? (float) juce::jlimit (-32.0, 32.0, y) : 0.0f;
        }
        if (mono)
            out[1][i] = out[0][i];
        outPeak[0] = juce::jmax (outPeak[0], std::abs (out[0][i]));
        outPeak[1] = juce::jmax (outPeak[1], std::abs (out[1][i]));
    }
    if (bad)
        engine.reset();

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeak[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (inPeak[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (outPeak[1]));
}
} // namespace ofx::resonancesuppressor
