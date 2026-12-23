#include "ParallelHarmonicsProcessor.h"

#include "ParallelHarmonicsEditor.h"
#include "ParallelHarmonicsIds.h"
#include "ParallelHarmonicsPresets.h"
#include "ParallelHarmonicsStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::parallelharmonics
{
using namespace core;

static float dbOrZero (float db) { return db <= -59.9f ? 0.0f : (float) dsp::dbToGain (db); }
static constexpr double kQ = 0.70710678;

juce::AudioProcessor::BusesProperties ParallelHarmonicsProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ParallelHarmonicsProcessor::createLayout()
{
    TextFn infText = [] (float v, int) { return v <= -59.9f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    ParseFn infParse = [] (const juce::String& t) { return t.containsIgnoreCase ("inf") ? -60.0f : t.getFloatValue(); };
    TextFn hz = [] (float v, int) { return formatFrequency (v); };
    ParseFn hzParse = [] (const juce::String& t) { return parseFrequency (t); };
    const juce::StringArray types { "Off", "Peak", "Low shelf", "High shelf", "Low-pass", "High-pass" };
    // defaults: type, frequency, gain, q
    const float defs[2][4][4] = {
        { { 5, 1500, 0, 0.71f }, { 1, 5000, 0, 1.0f }, { 3, 8000, 0, 0.71f }, { 0, 12000, 0, 1.0f } },
        { { 4, 300, 0, 0.71f }, { 1, 120, 0, 1.0f }, { 2, 80, 0, 0.71f }, { 0, 200, 0, 1.0f } } };
    APVTS::ParameterLayout l;
    for (int g = 0; g < 2; ++g)
    {
        const juce::String gen = g == 0 ? "High" : "Low";
        for (int b = 0; b < 4; ++b)
        {
            const auto* id = g == 0 ? ids::edgeBand[b] : ids::bodyBand[b];
            const juce::String pre = gen + " pre-EQ " + juce::String (b + 1);
            l.add (makeChoice (id[0], (pre + " type").toRawUTF8(), types, (int) defs[g][b][0]));
            l.add (makeFloat (id[1], (pre + " frequency").toRawUTF8(), logRange (20.f, 20000.f), defs[g][b][1], "Hz", 0, hz, hzParse));
            l.add (makeFloat (id[2], (pre + " gain").toRawUTF8(), linearRange (-18.f, 18.f, 0.1f), defs[g][b][2], "dB", 1));
            l.add (makeFloat (id[3], (pre + " Q").toRawUTF8(), logRange (0.3f, 10.f), defs[g][b][3], "", 2));
        }
    }
    l.add (makeFloat (ids::edgeSend, "High drive", linearRange (0.f, 36.f, 0.1f), 12.f, "dB", 1));
    l.add (makeFloat (ids::edgeReturn, "High level", linearRange (-60.f, 12.f, 0.1f), -12.f, "dB", 1, infText, infParse));
    l.add (makeFloat (ids::bodySend, "Low drive", linearRange (0.f, 36.f, 0.1f), 12.f, "dB", 1));
    l.add (makeFloat (ids::bodyReturn, "Low level", linearRange (-60.f, 12.f, 0.1f), -12.f, "dB", 1, infText, infParse));
    l.add (makeChoice (ids::harmonicsMode, "Harmonics", { "Even", "Odd", "Balanced", "Full" }, 2));
    l.add (makeChoice (ids::tapeSpeed, "Colour rate", { "Off", "Low", "Medium", "High" }, 0));
    l.add (makeFloat (ids::tapeDepth, "Colour depth", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeBool (ids::eqBypass, "Pre-EQ off", false));
    l.add (makeFloat (ids::mix, "Mix", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.f, 12.f, 0.1f), 0.f, "dB", 1));
    return l;
}

ParallelHarmonicsProcessor::ParallelHarmonicsProcessor()
    : OfxProcessor (makeBuses(), "ParallelHarmonics", createLayout()), presets (apvts, "ParallelHarmonics", makeFactoryPresets())
{
    registerStrings();
    for (int g = 0; g < 2; ++g)
        for (int b = 0; b < 4; ++b)
            for (int k = 0; k < 4; ++k)
                pBand[g][b][k] = apvts.getRawParameterValue (g == 0 ? ids::edgeBand[b][k] : ids::bodyBand[b][k]);
    pSend[0] = apvts.getRawParameterValue (ids::edgeSend);
    pSend[1] = apvts.getRawParameterValue (ids::bodySend);
    pRet[0] = apvts.getRawParameterValue (ids::edgeReturn);
    pRet[1] = apvts.getRawParameterValue (ids::bodyReturn);
    pMode = apvts.getRawParameterValue (ids::harmonicsMode);
    pSpeed = apvts.getRawParameterValue (ids::tapeSpeed);
    pDepth = apvts.getRawParameterValue (ids::tapeDepth);
    pEqByp = apvts.getRawParameterValue (ids::eqBypass);
    pMix = apvts.getRawParameterValue (ids::mix);
    pOut = apvts.getRawParameterValue (ids::outGain);
}

juce::AudioProcessorEditor* ParallelHarmonicsProcessor::createEditor() { return new ParallelHarmonicsEditor (*this); }

void ParallelHarmonicsProcessor::updateEq (bool force)
{
    for (int g = 0; g < 2; ++g)
        for (int b = 0; b < 4; ++b)
        {
            bool changed = force;
            float v[4];
            for (int k = 0; k < 4; ++k)
            {
                v[k] = pBand[g][b][k]->load();
                changed = changed || v[k] != lastBand[g][b][k];
            }
            if (! changed)
                continue;
            for (int k = 0; k < 4; ++k)
                lastBand[g][b][k] = v[k];
            static const dsp::BiquadType map[] = { dsp::BiquadType::Peak, dsp::BiquadType::Peak, dsp::BiquadType::LowShelf,
                                                   dsp::BiquadType::HighShelf, dsp::BiquadType::LowPass, dsp::BiquadType::HighPass };
            const int t = juce::jlimit (0, 5, (int) v[0]);
            bandOn[g][b] = t > 0;
            if (t == 0)
                continue;
            const auto c = dsp::makeBiquadCoeffs (map[t], fs, v[1], v[3], v[2]);
            for (int ch = 0; ch < 2; ++ch)
                eq[g][ch][b].setCoeffs (c);
        }
}

void ParallelHarmonicsProcessor::updateTape (float speed)
{
    const int s = (int) speed;
    const double corner = s == 1 ? 8000.0 : s == 2 ? 14000.0 : 19000.0;
    const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, std::min (corner, 0.45 * fs), kQ);
    for (auto& f : tapeLp)
        f.setCoeffs (c);
    const double wow = s == 1 ? 0.8 : s == 2 ? 0.5 : 0.3, flut = s == 1 ? 5.0 : s == 2 ? 7.0 : 9.0;
    wowInc = 2.0 * dsp::kPi * wow / fs;
    flutInc = 2.0 * dsp::kPi * flut / fs;
}

void ParallelHarmonicsProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    os.prepare (4, maxBlockSize, 2);
    maxChunk = juce::jmax (1, maxBlockSize);
    latency = juce::jmax (0, os.getLatencySamples());
    // a block is written into the ring before its delayed dry part is read: the ring must hold both
    ringMask = juce::nextPowerOfTwo (maxChunk + latency + 1) - 1;
    setLatencySamples (latency);
    scratch.setSize (4, maxBlockSize);
    scratch.clear();
    const auto dcc = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, 20.0, kQ);
    for (int c = 0; c < 2; ++c)
    {
        ring[c].assign ((size_t) (ringMask + 1), 0.0f);
        for (int g = 0; g < 2; ++g)
        {
            dcb[g][c].reset();
            dcb[g][c].setCoeffs (dcc);
            for (int b = 0; b < 4; ++b)
                eq[g][c][b].reset();
        }
        tapeLp[c].reset();
    }
    ringPos = 0;
    updateEq (true);
    updateTape (pSpeed->load());
    lastSpeed = pSpeed->load();
    for (auto* s : { &sRet[0], &sRet[1], &sMix, &sOut, &sDepth })
        s->reset (fs, 0.02);
    for (auto* s : { &sSend[0], &sSend[1], &sW[0], &sW[1], &sW[2], &sW[3] })
        s->reset (fs * 2.0, 0.02);
    for (int g = 0; g < 2; ++g)
    {
        sRet[g].setCurrentAndTargetValue (dbOrZero (pRet[g]->load()));
        sSend[g].setCurrentAndTargetValue ((float) dsp::dbToGain (pSend[g]->load()));
    }
    sMix.setCurrentAndTargetValue (0.01f * pMix->load());
    sOut.setCurrentAndTargetValue ((float) dsp::dbToGain (pOut->load()));
    sDepth.setCurrentAndTargetValue (0.01f * pDepth->load());
    static const float W[4][4] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0.7f, 0.7f, 0, 0 }, { 0.5f, 0.5f, 0.35f, 0.35f } };
    for (int k = 0; k < 4; ++k)
        sW[k].setCurrentAndTargetValue (W[juce::jlimit (0, 3, (int) pMode->load())][k]);
}

void ParallelHarmonicsProcessor::onHostReset() noexcept
{
    os.reset();
    for (int c = 0; c < 2; ++c)
    {
        std::fill (ring[c].begin(), ring[c].end(), 0.0f);
        for (int g = 0; g < 2; ++g)
        {
            dcb[g][c].reset();
            for (int b = 0; b < 4; ++b)
                eq[g][c][b].reset();
        }
        tapeLp[c].reset();
    }
    ringPos = 0;
}

void ParallelHarmonicsProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    // blocks larger than announced in prepareToPlay() are split: scratch, oversampler and ring are sized for maxChunk
    const int total = buffer.getNumSamples();
    if (total <= maxChunk)
        return processChunk (buffer);
    for (int start = 0; start < total; start += maxChunk)
    {
        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, juce::jmin (maxChunk, total - start));
        processChunk (view);
    }
}

void ParallelHarmonicsProcessor::processChunk (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    updateEq (false);
    const float speed = pSpeed->load();
    if (speed != lastSpeed)
    {
        updateTape (speed);
        lastSpeed = speed;
    }
    const bool tapeOn = speed > 0.5f;
    const bool eqOff = pEqByp->load() > 0.5f;
    for (int g = 0; g < 2; ++g)
    {
        sRet[g].setTargetValue (dbOrZero (pRet[g]->load()));
        sSend[g].setTargetValue ((float) dsp::dbToGain (pSend[g]->load()));
    }
    sMix.setTargetValue (0.01f * pMix->load());
    sOut.setTargetValue ((float) dsp::dbToGain (pOut->load()));
    sDepth.setTargetValue (0.01f * pDepth->load());
    static const float W[4][4] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0.7f, 0.7f, 0, 0 }, { 0.5f, 0.5f, 0.35f, 0.35f } };
    for (int k = 0; k < 4; ++k)
        sW[k].setTargetValue (W[juce::jlimit (0, 3, (int) pMode->load())][k]);

    float* d[2] = { buffer.getWritePointer (0), buffer.getWritePointer (nch - 1) };
    float inPeak[2] = { 0.f, 0.f }, outPeak[2] = { 0.f, 0.f };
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
        for (int c = 0; c < nch; ++c)
        {
            inPeak[c] = juce::jmax (inPeak[c], std::abs (v[c]));
            ring[c][(size_t) ((ringPos + i) & ringMask)] = v[c];
            for (int g = 0; g < 2; ++g)
            {
                double x = v[c];
                if (! eqOff)
                    for (int b = 0; b < 4; ++b)
                        if (bandOn[g][b])
                            x = eq[g][c][b].process (x);
                scratch.setSample (g * 2 + c, i, (float) x);
            }
        }
    }

    juce::dsp::AudioBlock<float> block (scratch.getArrayOfWritePointers(), 4, (size_t) n);
    auto up = os.upsample (block);
    const int nUp = (int) up.getNumSamples();
    for (int i = 0; i < nUp; ++i)
    {
        const double w2 = sW[0].getNextValue(), w3 = sW[1].getNextValue(), w4 = sW[2].getNextValue(), w5 = sW[3].getNextValue();
        for (int g = 0; g < 2; ++g)
        {
            const double gain = sSend[g].getNextValue();
            for (int c = 0; c < nch; ++c)
            {
                float* s = up.getChannelPointer ((size_t) (g * 2 + c));
                const double u = std::tanh (gain * (double) s[i]);
                const double u2 = u * u, u3 = u2 * u, u4 = u2 * u2;
                s[i] = (float) (w2 * u2 + w3 * u3 + w4 * u4 + w5 * u4 * u);
            }
        }
    }
    os.downsample (block);

    for (int i = 0; i < n; ++i)
    {
        const double rE = sRet[0].getNextValue(), rB = sRet[1].getNextValue();
        const double gMix = sMix.getNextValue(), gOut = sOut.getNextValue(), depth = sDepth.getNextValue();
        double mod = 1.0;
        if (tapeOn)
        {
            mod = 1.0 + 0.05 * depth * (0.6 * std::sin (wowPhase) + 0.4 * std::sin (flutPhase));
            wowPhase += wowInc;
            flutPhase += flutInc;
            if (wowPhase > dsp::kTwoPi)
                wowPhase -= dsp::kTwoPi;
            if (flutPhase > dsp::kTwoPi)
                flutPhase -= dsp::kTwoPi;
        }
        for (int c = 0; c < nch; ++c)
        {
            const double dry = ring[c][(size_t) ((ringPos + i - latency) & ringMask)];
            const double we = dcb[0][c].process (scratch.getSample (c, i));
            const double wb = dcb[1][c].process (scratch.getSample (2 + c, i));
            double wet = rE * we + rB * wb;
            if (tapeOn)
            {
                const double k = 1.0 + 2.0 * depth;
                wet = tapeLp[c].process (std::tanh (k * wet * mod) / k);
            }
            double y = (dry + gMix * wet) * gOut;
            if (! std::isfinite (y))
                y = 0.0;
            const float yf = juce::jlimit (-16.0f, 16.0f, (float) y);
            d[c][i] = yf;
            outPeak[c] = juce::jmax (outPeak[c], std::abs (yf));
        }
    }
    ringPos = (ringPos + n) & ringMask;
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeak[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (inPeak[nch - 1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (outPeak[nch - 1]));
}
} // namespace ofx::parallelharmonics
