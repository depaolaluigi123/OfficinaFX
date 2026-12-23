#include "BassHarmonicsProcessor.h"

#include "BassHarmonicsEditor.h"
#include "BassHarmonicsIds.h"
#include "BassHarmonicsPresets.h"
#include "BassHarmonicsStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::bassharmonics
{
using namespace core;

enum P { pMode, pFreq, pHarm, pDecay, pOrig, pSub, pRange, pAlign, pDirect, pResp, pHp, pMon, pOut };

static float dbOrZero (float db) { return db <= -59.9f ? 0.0f : (float) dsp::dbToGain (db); }

juce::AudioProcessor::BusesProperties BassHarmonicsProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout BassHarmonicsProcessor::createLayout()
{
    TextFn infText = [] (float v, int) { return v <= -59.9f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    ParseFn infParse = [] (const juce::String& t) { return t.containsIgnoreCase ("inf") ? -60.0f : t.getFloatValue(); };
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Harmonics", "Subharmonic", "Both" }, 2));
    l.add (makeFloat (ids::frequency, "Frequency", logRange (20.f, 250.f), 100.f, "Hz", 0, [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::harmonics, "Harmonics", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeFloat (ids::harmonicsDecay, "Harmonics decay", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeFloat (ids::origBass, "Original bass", linearRange (-60.f, 0.f, 0.1f), 0.f, "dB", 1, infText, infParse));
    l.add (makeFloat (ids::subAmount, "Sub amount", linearRange (0.f, 100.f, 0.1f), 50.f, "%", 0));
    l.add (makeFloat (ids::subRange, "Sub range", linearRange (25.f, 80.f, 0.1f), 50.f, "Hz", 0));
    l.add (makeFloat (ids::subAlign, "Sub delay", linearRange (0.f, 10.f, 0.1f), 0.f, "ms", 1));
    l.add (makeFloat (ids::direct, "Direct", linearRange (-60.f, 6.f, 0.1f), 0.f, "dB", 1, infText, infParse));
    l.add (makeChoice (ids::response, "Response", { "Tight", "Loose" }, 0));
    l.add (makeChoice (ids::highpass, "High-pass", { "Off", "20 Hz", "30 Hz", "40 Hz", "50 Hz", "60 Hz" }, 0));
    l.add (makeChoice (ids::monitor, "Monitor", { "Off", "Harmonics only", "Sub only" }, 0));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.f, 12.f, 0.1f), 0.f, "dB", 1));
    return l;
}

BassHarmonicsProcessor::BassHarmonicsProcessor()
    : OfxProcessor (makeBuses(), "BassHarmonics", createLayout()), presets (apvts, "BassHarmonics", makeFactoryPresets())
{
    registerStrings();
    const char* names[] = { ids::mode, ids::frequency, ids::harmonics, ids::harmonicsDecay, ids::origBass, ids::subAmount,
                            ids::subRange, ids::subAlign, ids::direct, ids::response, ids::highpass, ids::monitor, ids::outGain };
    for (int i = 0; i < 13; ++i)
        p[i] = apvts.getRawParameterValue (names[i]);
}

juce::AudioProcessorEditor* BassHarmonicsProcessor::createEditor() { return new BassHarmonicsEditor (*this); }

void BassHarmonicsProcessor::updateFilters (bool force)
{
    const float f = p[pFreq]->load(), r = p[pRange]->load(), hp = p[pHp]->load(), rs = p[pResp]->load();
    const float dc = p[pDecay]->load(), al = p[pAlign]->load();
    if (force || f != lastFreq)
    {
        const auto lp = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, f, 0.70710678);
        const auto gl = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, std::min (6.0 * f, 0.45 * fs), 0.70710678);
        const auto xh = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, f, 0.70710678);
        for (auto& c : ch)
            for (int i = 0; i < 2; ++i)
            {
                c.xh[i].setCoeffs (xh);
                c.lp[i].setCoeffs (lp);
                c.gLp[i].setCoeffs (gl);
            }
        lastFreq = f;
    }
    if (force || r != lastRange)
    {
        const auto det = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, 2.0 * r, 0.70710678);
        const auto sl = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, r, 0.70710678);
        for (auto& c : ch)
        {
            c.det.setCoeffs (det);
            for (auto& s : c.sLp)
                s.setCoeffs (sl);
        }
        lastRange = r;
    }
    if (force || hp != lastHp)
    {
        const auto h = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, 20.0 + 10.0 * std::max (0.0f, hp - 1.0f), 0.70710678);
        for (auto& c : ch)
        {
            c.hp.setCoeffs (h);
            c.hpR.setCoeffs (h);
        }
        lastHp = hp;
    }
    if (force || rs != lastResp)
    {
        envCoef = 1.0 - std::exp (-1.0 / (fs * (rs < 0.5f ? 0.015 : 0.060)));
        lastResp = rs;
    }
    if (force || dc != lastDecay)
    {
        decayR = 0.95 - 0.9 * dc / 100.0;
        lastDecay = dc;
    }
    if (force || al != lastAlign)
    {
        delaySamples = juce::jlimit (0, kRing - 1, (int) std::lround (al * 0.001 * fs));
        lastAlign = al;
    }
}

void BassHarmonicsProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    const auto dcCoef = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, 20.0, 0.70710678);
    for (auto& c : ch)
    {
        c = Chan();
        c.ring.assign ((size_t) kRing, 0.0f);
        c.dc.setCoeffs (dcCoef);
    }
    updateFilters (true);
    for (auto* s : { &sDirect, &sOrig, &sHarm, &sSub, &sOut })
        s->reset (fs, 0.02);
    sDirect.setCurrentAndTargetValue (dbOrZero (p[pDirect]->load()));
    sOrig.setCurrentAndTargetValue (dbOrZero (p[pOrig]->load()));
    sHarm.setCurrentAndTargetValue (0.01f * p[pHarm]->load());
    sSub.setCurrentAndTargetValue (0.01f * p[pSub]->load());
    sOut.setCurrentAndTargetValue ((float) dsp::dbToGain (p[pOut]->load()));
}

void BassHarmonicsProcessor::onHostReset() noexcept
{
    for (auto& c : ch)
    {
        for (int i = 0; i < 2; ++i)
        {
            c.lp[i].reset();
            c.xh[i].reset();
            c.gLp[i].reset();
            c.sLp[i].reset();
        }
        c.hp.reset();
        c.hpR.reset();
        c.dc.reset();
        c.det.reset();
        c.e2 = c.prevSl = 0.0;
        c.armed = c.flip = false;
        std::fill (c.ring.begin(), c.ring.end(), 0.0f);
        c.pos = 0;
    }
}

void BassHarmonicsProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    updateFilters (false);
    const int mode = (int) p[pMode]->load(), mon = (int) p[pMon]->load();
    const bool hpOn = p[pHp]->load() > 0.5f;
    const bool useH = mode != 1 && mon != 2, useS = mode != 0 && mon != 1;
    const bool passDry = mon == 0;
    sDirect.setTargetValue (passDry ? dbOrZero (p[pDirect]->load()) : 0.0f);
    sOrig.setTargetValue (passDry ? dbOrZero (p[pOrig]->load()) : 0.0f);
    sHarm.setTargetValue (useH ? 0.01f * p[pHarm]->load() : 0.0f);
    sSub.setTargetValue (useS ? 0.01f * p[pSub]->load() : 0.0f);
    sOut.setTargetValue ((float) dsp::dbToGain (p[pOut]->load()));

    const double r = decayR, norm = 1.0 / (1.0 + r + r * r + r * r * r);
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
        const double gD = sDirect.getNextValue(), gO = sOrig.getNextValue(), gH = sHarm.getNextValue();
        const double gS = sSub.getNextValue(), gOut = sOut.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            auto& s = ch[c];
            inPeak[c] = juce::jmax (inPeak[c], std::abs (v[c]));
            const double x = v[c];
            const double band = s.lp[1].process (s.lp[0].process (x));
            const double high = s.xh[1].process (s.xh[0].process (x));
            const double res = x - band - high; // allpass residual: makes unity gains an exact null
            const double resHp = hpOn ? s.hpR.process (res) : res;
            const double bandHp = hpOn ? s.hp.process (band) : band;
            s.e2 += envCoef * (bandHp * bandHp - s.e2);
            s.e2 = dsp::flushTiny (s.e2);
            const double e = std::sqrt (2.0 * s.e2);
            double harm = 0.0, sub = 0.0;
            if (e > 1.0e-5)
            {
                const double u = std::clamp (bandHp / e, -1.0, 1.0);
                const double t2 = 2.0 * u * u - 1.0, t3 = 4.0 * u * u * u - 3.0 * u;
                const double t4 = 2.0 * u * t3 - t2, t5 = 2.0 * u * t4 - t3;
                harm = e * norm * (t2 + r * t3 + r * r * t4 + r * r * r * t5);
            }
            harm = s.gLp[1].process (s.gLp[0].process (s.dc.process (harm)));
            const double sl = s.det.process (band);
            if (sl > 0.1 * e)
                s.armed = true;
            if (s.armed && sl <= 0.0)
            {
                s.armed = false;
                s.flip = ! s.flip;
            }
            if (e < 1.0e-3)
                s.armed = false;
            sub = s.sLp[1].process (s.sLp[0].process (s.flip ? 1.0 : -1.0)) * e * 0.9;
            s.ring[(size_t) s.pos] = (float) sub;
            sub = s.ring[(size_t) ((s.pos - delaySamples) & (kRing - 1))];
            s.pos = (s.pos + 1) & (kRing - 1);
            double y = gD * high + gO * bandHp + std::min (gD, gO) * resHp + gH * harm + gS * sub;
            y *= gOut;
            if (! std::isfinite (y))
                y = 0.0;
            const float yf = juce::jlimit (-16.0f, 16.0f, (float) y);
            d[c][i] = yf;
            outPeak[c] = juce::jmax (outPeak[c], std::abs (yf));
        }
    }
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeak[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (inPeak[nch - 1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (outPeak[nch - 1]));
}
} // namespace ofx::bassharmonics
