#include "FeedbackSuppressorProcessor.h"

#include "FeedbackSuppressorEditor.h"
#include "FeedbackSuppressorIds.h"
#include "FeedbackSuppressorPresets.h"
#include "FeedbackSuppressorStrings.h"

namespace ofx::feedbacksuppressor
{
using namespace core;

juce::AudioProcessor::BusesProperties FeedbackSuppressorProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout FeedbackSuppressorProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Setup", "Live" }, kLive));
    l.add (makeFloat (ids::maxNotches, "Max notches", linearRange (4.0f, 24.0f, 1.0f), 12.0f, "", 0));
    l.add (makeFloat (ids::sensitivity, "Sensitivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::notchDepth, "Notch depth", linearRange (-40.0f, -3.0f, 0.5f), -18.0f, "dB", 1));
    l.add (makeFloat (ids::notchWidth, "Notch width", logRange (0.0125f, 0.2f), 0.05f, "oct", 3));
    l.add (makeFloat (ids::release, "Release", logRange (0.5f, 30.0f), 5.0f, "s", 1));
    l.add (makeBool (ids::reset, "Reset", false));
    l.add (makeFloat (ids::gainOut, "Output gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

FeedbackSuppressorProcessor::FeedbackSuppressorProcessor()
    : OfxProcessor (makeBuses(), "FeedbackSuppressor", createLayout()),
      presets (apvts, "FeedbackSuppressor", makeFactoryPresets())
{
    registerStrings();
    for (int i = 0; i < kMaxSlots; ++i)
    {
        uiFreq[i].store (0.0f);
        uiDepth[i].store (0.0f);
        uiState[i].store (0);
    }
}

juce::AudioProcessorEditor* FeedbackSuppressorProcessor::createEditor()
{
    return new FeedbackSuppressorEditor (*this);
}

void FeedbackSuppressorProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    engine.prepare (sampleRate);
    prevReset = val (ids::reset);
    lastGainDb = val (ids::gainOut);
    numActive.store (0);
    for (auto& s : uiState)
        s.store (0);
}

void FeedbackSuppressorProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && nch == 2;

    DetectorSettings s;
    s.live = (int) val (ids::mode) == kLive;
    s.sensitivity = val (ids::sensitivity);
    s.depthDb = val (ids::notchDepth);
    s.widthOct = val (ids::notchWidth);
    s.releaseSec = val (ids::release);
    s.maxNotches = (int) val (ids::maxNotches);

    const float rs = val (ids::reset);
    if (rs > 0.5f && prevReset <= 0.5f)
    {
        engine.clearAll();
        resetDone.store (true);
    }
    prevReset = rs;
    if (const unsigned m = lockMask.exchange (0))
        for (int i = 0; i < kMaxSlots; ++i)
            if (m & (1u << i))
                engine.toggleLock (i);
    if (const unsigned m = deleteMask.exchange (0))
        for (int i = 0; i < kMaxSlots; ++i)
            if (m & (1u << i))
                engine.remove (i);

    const double gOut = val (ids::gainOut);
    float peak[2] = { 0.0f, 0.0f };
    constexpr int kChunk = 32;
    int done = 0;
    while (done < n)
    {
        const int len = juce::jmin (kChunk, n - done);
        engine.updateNotches (len, s);
        for (int i = done; i < done + len; ++i)
        {
            double x[2] = { 0.0, 0.0 };
            for (int c = 0; c < nch; ++c)
            {
                const float v = buffer.getReadPointer (c)[i];
                x[c] = std::isfinite (v) ? (double) v : 0.0;
            }
            if (nch == 1)
                x[1] = x[0];
            const double sum = 0.5 * (x[0] + x[1]);
            engine.analyse ((float) sum, s);
            if (mono)
                x[0] = x[1] = sum;
            engine.process (x[0], x[1], ! mono && nch == 2);
            const double u = ((double) (i + 1)) / n;
            const double g = dsp::dbToGain (lastGainDb + (gOut - lastGainDb) * u);
            for (int c = 0; c < nch; ++c)
            {
                const double o = (mono ? x[0] : x[c]) * g;
                const float v = (float) juce::jlimit (-16.0, 16.0, std::isfinite (o) ? o : 0.0);
                buffer.getWritePointer (c)[i] = v;
                peak[c] = juce::jmax (peak[c], std::abs (v));
            }
        }
        done += len;
    }
    lastGainDb = (float) gOut;

    numActive.store (engine.countActive());
    for (int i = 0; i < kMaxSlots; ++i)
    {
        const auto& nt = engine.getNotch (i);
        uiFreq[i].store ((float) nt.freq);
        uiDepth[i].store ((float) nt.curDb);
        uiState[i].store (! nt.active ? 0 : nt.locked ? 2 : nt.fixed ? 3 : 1);
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::feedbacksuppressor
