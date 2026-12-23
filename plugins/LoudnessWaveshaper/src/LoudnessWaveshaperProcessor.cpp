#include "LoudnessWaveshaperProcessor.h"

#include "LoudnessWaveshaperEditor.h"
#include "LoudnessWaveshaperIds.h"
#include "LoudnessWaveshaperPresets.h"
#include "LoudnessWaveshaperCurve.h"
#include "LoudnessWaveshaperStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::loudnesswaveshaper
{
using namespace core;

enum P { pIn, pEffect, pCurve, pSplit, pClip, pOut, pOn };

juce::AudioProcessor::BusesProperties LoudnessWaveshaperProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout LoudnessWaveshaperProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::inGain, "Input gain", linearRange (-6.f, 12.f, 0.1f), 0.f, "dB", 1));
    l.add (makeFloat (ids::effect, "Effect Amount", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeFloat (ids::curve, "Shape", linearRange (-50.f, 50.f, 0.1f), 0.f, "", 0));
    l.add (makeBool (ids::bandSplit, "3-Band", false));
    l.add (makeBool (ids::clip0dB, "Clip 0 dB", true));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.f, 12.f, 0.1f), 0.f, "dB", 1));
    l.add (makeBool (ids::inOn, "Effect on", true));
    return l;
}

LoudnessWaveshaperProcessor::LoudnessWaveshaperProcessor()
    : OfxProcessor (makeBuses(), "LoudnessWaveshaper", createLayout()), presets (apvts, "LoudnessWaveshaper", makeFactoryPresets())
{
    registerStrings();
    const char* names[] = { ids::inGain, ids::effect, ids::curve, ids::bandSplit, ids::clip0dB, ids::outGain, ids::inOn };
    for (int i = 0; i < 7; ++i)
        p[i] = apvts.getRawParameterValue (names[i]);
}

juce::AudioProcessorEditor* LoudnessWaveshaperProcessor::createEditor() { return new LoudnessWaveshaperEditor (*this); }

void LoudnessWaveshaperProcessor::prepareDsp (double fs, int maxBlockSize)
{
    maxChunk = juce::jmax (1, maxBlockSize);
    os.prepare (maxChunk, 2); // 4x, linear phase: the difference is added to the delayed input
    latency = juce::jmax (0, os.getLatencySamples());
    setLatencySamples (latency);
    // a block is written into the ring before its delayed dry part is read: the ring must hold both
    const int ringSize = juce::nextPowerOfTwo (maxChunk + latency + 1);
    ringMask = ringSize - 1;
    for (int c = 0; c < 2; ++c)
    {
        ring[c].assign ((size_t) ringSize, 0.0f);
        xo[c].prepare (fs * 4.0, 3);
        xo[c].setFrequency (0, 250.0);
        xo[c].setFrequency (1, 3000.0);
    }
    ringPos = 0;
    sIn.reset (fs, 0.02);
    sOut.reset (fs, 0.02);
    sEffect.reset (fs * 4.0, 0.02);
    sIn.setCurrentAndTargetValue ((float) dsp::dbToGain (p[pIn]->load()));
    sOut.setCurrentAndTargetValue ((float) dsp::dbToGain (p[pOut]->load()));
    sEffect.setCurrentAndTargetValue (p[pOn]->load() > 0.5f ? 0.01 * p[pEffect]->load() : 0.0);
}

void LoudnessWaveshaperProcessor::onHostReset() noexcept
{
    os.reset();
    for (int c = 0; c < 2; ++c)
    {
        std::fill (ring[c].begin(), ring[c].end(), 0.0f);
        xo[c].reset();
    }
    ringPos = 0;
}

void LoudnessWaveshaperProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    // blocks larger than announced in prepareToPlay() are split: the oversampler and the ring are sized for maxChunk
    const int total = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    float inPeak[2] = { 0.f, 0.f }, outPeak[2] = { 0.f, 0.f };
    for (int start = 0; start < total; start += maxChunk)
        processChunk (buffer, start, juce::jmin (maxChunk, total - start), inPeak, outPeak);
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeak[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (inPeak[nch - 1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (outPeak[nch - 1]));
}

void LoudnessWaveshaperProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, float* inPeak, float* outPeak)
{
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool on = p[pOn]->load() > 0.5f;
    const bool split = p[pSplit]->load() > 0.5f;
    const bool clip = p[pClip]->load() > 0.5f;
    const double k = p[pCurve]->load() / 50.0;
    sIn.setTargetValue (on ? (float) dsp::dbToGain (p[pIn]->load()) : 1.0f);
    sOut.setTargetValue ((float) dsp::dbToGain (p[pOut]->load()));
    sEffect.setTargetValue (on ? 0.01 * p[pEffect]->load() : 0.0);

    float* d[2] = { buffer.getWritePointer (0, start), buffer.getWritePointer (nch - 1, start) };
    for (int i = 0; i < n; ++i)
    {
        float v[2];
        for (int c = 0; c < 2; ++c)
        {
            v[c] = d[c][i];
            if (! std::isfinite (v[c]))
                v[c] = 0.0f;
        }
        if (isMonoOn())
            v[0] = v[1] = 0.5f * (v[0] + v[1]);
        const float g = sIn.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            inPeak[c] = juce::jmax (inPeak[c], std::abs (v[c]));
            d[c][i] = v[c] * g; // shaper input, kept in the buffer
            ring[c][(size_t) ((ringPos + i) & ringMask)] = v[c] * g;
        }
    }

    // oversampled stage: replace the signal by the shaper's difference e * (s(x) - x)
    juce::dsp::AudioBlock<float> block = juce::dsp::AudioBlock<float> (buffer.getArrayOfWritePointers(), (size_t) nch, (size_t) buffer.getNumSamples())
                                             .getSubBlock ((size_t) start, (size_t) n);
    auto up = os.upsample (block);
    const int nUp = (int) up.getNumSamples();
    for (int i = 0; i < nUp; ++i)
    {
        const double e = sEffect.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            float* s = up.getChannelPointer ((size_t) c);
            const double x = (double) s[i];
            double diff;
            if (e <= 0.0)
                diff = 0.0;
            else if (split)
            {
                double b[3];
                xo[c].process (x, b);
                diff = 0.0;
                for (int j = 0; j < 3; ++j)
                    diff += shaperTransfer (b[j], e, k) - b[j];
            }
            else
                diff = shaperTransfer (x, e, k) - x;
            s[i] = (float) diff;
        }
    }
    os.downsample (up, block);

    for (int i = 0; i < n; ++i)
    {
        const float go = sOut.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            const float dry = ring[c][(size_t) ((ringPos + i - latency) & ringMask)];
            float y = (dry + d[c][i]) * go;
            if (! std::isfinite (y))
                y = 0.0f;
            y = clip ? juce::jlimit (-1.0f, 1.0f, y) : juce::jlimit (-32.0f, 32.0f, y);
            d[c][i] = y;
            outPeak[c] = juce::jmax (outPeak[c], std::abs (y));
        }
    }
    ringPos = (ringPos + n) & ringMask;
}
} // namespace ofx::loudnesswaveshaper
