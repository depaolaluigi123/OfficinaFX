#include "ExciterProcessor.h"

#include "ExciterEditor.h"
#include "ExciterIds.h"
#include "ExciterPresets.h"
#include "ExciterStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::exciter
{
using namespace core;

static float dbOrZero (float db) { return db <= -59.9f ? 0.0f : (float) dsp::dbToGain (db); }
static constexpr double kQ = 0.70710678;

juce::AudioProcessor::BusesProperties ExciterProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExciterProcessor::createLayout()
{
    TextFn infText = [] (float v, int) { return v <= -59.9f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    ParseFn infParse = [] (const juce::String& t) { return t.containsIgnoreCase ("inf") ? -60.0f : t.getFloatValue(); };
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::type, "Type", { "Classic", "Multiband" }, 0));
    l.add (makeFloat (ids::tune, "Tune", logRange (1000.f, 10000.f), 3000.f, "Hz", 0,
                      [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::harmonics, "Harmonics", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeFloat (ids::mix, "Mix", linearRange (0.f, 100.f, 0.1f), 30.f, "%", 0));
    l.add (makeFloat (ids::drive, "Drive", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeFloat (ids::noise, "Noise", linearRange (0.f, 100.f, 0.1f), 0.f, "%", 0));
    l.add (makeChoice (ids::mode, "Mode", { "A: odd-rich", "B: even-rich" }, 0));
    for (int b = 0; b < kBands; ++b)
        l.add (makeFloat (ids::bandDrive[b], ("Band " + juce::String (b + 1) + " drive").toRawUTF8(),
                          linearRange (0.f, 100.f, 0.1f), 0.f, "%", 0));
    for (int b = 0; b < kBands; ++b)
        l.add (makeFloat (ids::bandWidth[b], ("Band " + juce::String (b + 1) + " width").toRawUTF8(),
                          linearRange (0.f, 200.f, 0.1f), 100.f, "%", 0));
    l.add (makeFloat (ids::punch, "Punch", linearRange (0.f, 100.f, 0.1f), 0.f, "%", 0));
    l.add (makeFloat (ids::direct, "Direct", linearRange (-60.f, 6.f, 0.1f), 0.f, "dB", 1, infText, infParse));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.f, 12.f, 0.1f), 0.f, "dB", 1));
    return l;
}

ExciterProcessor::ExciterProcessor()
    : OfxProcessor (makeBuses(), "Exciter", createLayout()), presets (apvts, "Exciter", makeFactoryPresets())
{
    registerStrings();
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pType = get (ids::type);
    pTune = get (ids::tune);
    pHarm = get (ids::harmonics);
    pMix = get (ids::mix);
    pDrive = get (ids::drive);
    pNoise = get (ids::noise);
    pMode = get (ids::mode);
    for (int b = 0; b < kBands; ++b)
    {
        pBD[b] = get (ids::bandDrive[b]);
        pBW[b] = get (ids::bandWidth[b]);
    }
    pPunch = get (ids::punch);
    pDirect = get (ids::direct);
    pOut = get (ids::outGain);
}

juce::AudioProcessorEditor* ExciterProcessor::createEditor() { return new ExciterEditor (*this); }

void ExciterProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    os.prepare (kCh, maxBlockSize, 2);
    maxChunk = juce::jmax (1, maxBlockSize);
    latency = juce::jmax (0, os.getLatencySamples());
    // a block is written into the ring before its delayed dry part is read: the ring must hold both
    ringMask = juce::nextPowerOfTwo (maxChunk + latency + 1) - 1;
    setLatencySamples (latency);
    scratch.setSize (kCh, maxBlockSize);
    scratch.clear();
    wring.assign ((size_t) (ringMask + 1), 0.0f);
    const float freqs[] = { 150.f, 600.f, 2500.f, 8000.f };
    for (int c = 0; c < 2; ++c)
    {
        ring[c].assign ((size_t) (ringMask + 1), 0.0f);
        xo[c].prepare (fs, kBands);
        for (int i = 0; i < 4; ++i)
            xo[c].setFrequency (i, freqs[i]);
        for (int i = 0; i < 2; ++i)
        {
            scHp[c][i].reset();
            poHp[c][i].reset();
        }
        fast[c] = slow[c] = 0.0;
    }
    ringPos = 0;
    lastTune = -1.f;
    for (auto* s : { &sMix, &sNoise, &sDirect, &sOut, &sPunch })
        s->reset (fs, 0.02);
    sG.reset (fs * 2.0, 0.02);
    for (auto& s : sDrv)
        s.reset (fs * 2.0, 0.02);
    sMix.setCurrentAndTargetValue (0.01f * pMix->load());
    sNoise.setCurrentAndTargetValue (0.01f * pNoise->load());
    sDirect.setCurrentAndTargetValue (dbOrZero (pDirect->load()));
    sOut.setCurrentAndTargetValue ((float) dsp::dbToGain (pOut->load()));
    sPunch.setCurrentAndTargetValue (0.01f * pPunch->load());
    const float h = 0.01f * pHarm->load();
    sG.setCurrentAndTargetValue ((float) dsp::dbToGain (0.3 * pDrive->load()) * (1.0f + 3.0f * h));
    for (int b = 0; b < kBands; ++b)
        sDrv[b].setCurrentAndTargetValue (0.01f * pBD[b]->load());
}

void ExciterProcessor::onHostReset() noexcept
{
    os.reset();
    std::fill (wring.begin(), wring.end(), 0.0f);
    for (int c = 0; c < 2; ++c)
    {
        std::fill (ring[c].begin(), ring[c].end(), 0.0f);
        xo[c].reset();
        for (int i = 0; i < 2; ++i)
        {
            scHp[c][i].reset();
            poHp[c][i].reset();
        }
        fast[c] = slow[c] = 0.0;
    }
    ringPos = 0;
}

void ExciterProcessor::processDsp (juce::AudioBuffer<float>& buffer)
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

void ExciterProcessor::processChunk (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool multi = pType->load() > 0.5f;
    const bool evenMode = pMode->load() > 0.5f;
    const float tune = pTune->load();
    if (tune != lastTune)
    {
        const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, tune, kQ);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 2; ++i)
            {
                scHp[ch][i].setCoeffs (c);
                poHp[ch][i].setCoeffs (c);
            }
        lastTune = tune;
    }
    const float h = 0.01f * pHarm->load();
    sMix.setTargetValue (0.01f * pMix->load());
    sNoise.setTargetValue (0.01f * pNoise->load());
    sDirect.setTargetValue (dbOrZero (pDirect->load()));
    sOut.setTargetValue ((float) dsp::dbToGain (pOut->load()));
    sPunch.setTargetValue (0.01f * pPunch->load());
    const float gTarget = (float) dsp::dbToGain (0.3 * pDrive->load()) * (1.0f + 3.0f * h);
    sG.setTargetValue (gTarget);
    float width[kBands];
    for (int b = 0; b < kBands; ++b)
    {
        sDrv[b].setTargetValue (multi ? 0.01f * pBD[b]->load() : 0.0f);
        width[b] = 0.01f * pBW[b]->load();
    }

    float* d[2] = { buffer.getWritePointer (0), buffer.getWritePointer (nch - 1) };
    float inPeak[2] = { 0.f, 0.f }, outPeak[2] = { 0.f, 0.f };
    const int usedCh = multi ? kCh : 2;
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
        double bands[2][kBands];
        for (int c = 0; c < nch; ++c)
        {
            inPeak[c] = juce::jmax (inPeak[c], std::abs (v[c]));
            ring[c][(size_t) ((ringPos + i) & ringMask)] = v[c];
            if (multi)
            {
                xo[c].process (v[c], bands[c]);
                double sum = 0.0;
                for (int b = 0; b < kBands; ++b)
                    sum += bands[c][b];
                ring[c][(size_t) ((ringPos + i) & ringMask)] = (float) sum; // flat-magnitude (allpass) dry
                for (int b = 0; b < kBands; ++b)
                    scratch.setSample (c * kBands + b, i, (float) bands[c][b]);
            }
            else
                scratch.setSample (c, i, (float) scHp[c][1].process (scHp[c][0].process (v[c])));
        }
        double ws = 0.0;
        if (multi && nch == 2)
            for (int b = 0; b < kBands; ++b)
                ws += (width[b] - 1.0) * 0.5 * (bands[0][b] - bands[1][b]);
        wring[(size_t) ((ringPos + i) & ringMask)] = (float) ws;
    }

    juce::dsp::AudioBlock<float> block (scratch.getArrayOfWritePointers(), (size_t) usedCh, (size_t) n);
    auto up = os.upsample (block);
    const int nUp = (int) up.getNumSamples();
    for (int i = 0; i < nUp; ++i)
    {
        if (multi)
        {
            constexpr double g = 2.5;
            for (int b = 0; b < kBands; ++b)
            {
                const double amt = sDrv[b].getNextValue();
                for (int c = 0; c < nch; ++c)
                {
                    float* s = up.getChannelPointer ((size_t) (c * kBands + b));
                    s[i] = amt > 0.0 ? (float) (amt * (s[i] - std::tanh (g * s[i]) / g)) : 0.0f;
                }
            }
        }
        else
        {
            const double g = sG.getNextValue();
            const double norm = 1.0 / std::sqrt (g);
            for (int c = 0; c < nch; ++c)
            {
                float* s = up.getChannelPointer ((size_t) c);
                const double t = std::tanh (g * (double) s[i]);
                s[i] = (float) (norm * (evenMode ? std::abs (t) : t));
            }
        }
    }
    os.downsample (block);

    const auto fastC = 1.0 - std::exp (-1.0 / (fs * 0.001)), slowC = 1.0 - std::exp (-1.0 / (fs * 0.040));
    for (int i = 0; i < n; ++i)
    {
        const double gMix = sMix.getNextValue(), gNoise = sNoise.getNextValue(), gD = sDirect.getNextValue();
        const double gOut = sOut.getNextValue(), gPunch = sPunch.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            const double dry = ring[c][(size_t) ((ringPos + i - latency) & ringMask)];
            double y;
            if (multi)
            {
                double wet = 0.0;
                for (int b = 0; b < kBands; ++b)
                    wet += scratch.getSample (c * kBands + b, i);
                const double w = wring[(size_t) ((ringPos + i - latency) & ringMask)];
                wet += c == 0 ? w : -w;
                const double a = std::abs (dry);
                fast[c] += fastC * (a - fast[c]);
                slow[c] += slowC * (a - slow[c]);
                fast[c] = dsp::flushTiny (fast[c]);
                slow[c] = dsp::flushTiny (slow[c]);
                const double trans = std::min (2.0, std::max (0.0, (fast[c] - slow[c]) / (slow[c] + 1.0e-4)));
                y = gD * dry * (1.0 + gPunch * trans) + wet;
            }
            else
            {
                rng = rng * 1664525u + 1013904223u;
                double nz = 0.0;
                if (gNoise > 0.0)
                    nz = gNoise * 0.03 * ((double) (int32_t) rng / 2147483648.0);
                const double wet = poHp[c][1].process (poHp[c][0].process (scratch.getSample (c, i) + nz));
                y = dry + gMix * wet;
            }
            y *= gOut;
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
} // namespace ofx::exciter
