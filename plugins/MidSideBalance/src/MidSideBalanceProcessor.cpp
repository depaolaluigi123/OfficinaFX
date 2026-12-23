#include "MidSideBalanceProcessor.h"

#include "MidSideBalanceEditor.h"
#include "MidSideBalanceIds.h"
#include "MidSideBalancePresets.h"
#include "MidSideBalanceStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::midsidebalance
{
using namespace core;

namespace
{
    enum P { pC, pS, pLow, pHigh, pPunch, pXLo, pXHi, pMaster, kNumP };
    const char* const kIds[kNumP] = { ids::center, ids::sides, ids::low, ids::high, ids::punch, ids::crossoverLow,
                                      ids::crossoverHigh, ids::masterGain };
    constexpr float kMinusInf = -99.9f; // at or below this the gain is exactly zero
    double levelGain (float db) noexcept { return db <= kMinusInf ? 0.0 : dsp::dbToGain (db); }
    juce::String levelText (float v, int) { return v <= kMinusInf ? juce::String ("-inf") : juce::String (v, 1) + " dB"; }
    float levelParse (const juce::String& t) { return t.containsIgnoreCase ("inf") ? -100.0f : t.getFloatValue(); }
    double onePole (double ms, double fs) { return std::exp (-1.0 / (0.001 * ms * fs)); }
} // namespace

juce::AudioProcessor::BusesProperties MidSideBalanceProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout MidSideBalanceProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::center, "Center", linearRange (-100.0f, 12.0f, 0.1f), 0.0f, "dB", 1, levelText, levelParse));
    l.add (makeFloat (ids::sides, "Sides", linearRange (-100.0f, 12.0f, 0.1f), 0.0f, "dB", 1, levelText, levelParse));
    l.add (makeFloat (ids::low, "Low", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::high, "High", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::punch, "Punch", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::crossoverLow, "Low crossover", logRange (40.0f, 600.0f), 150.0f, "Hz", 0));
    l.add (makeFloat (ids::crossoverHigh, "High crossover", logRange (1000.0f, 16000.0f), 5000.0f, "Hz", 0));
    l.add (makeFloat (ids::masterGain, "Master gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

MidSideBalanceProcessor::MidSideBalanceProcessor()
    : OfxProcessor (makeBuses(), "MidSideBalance", createLayout()),
      presets (apvts, "MidSideBalance", makeFactoryPresets())
{
    registerStrings();
    for (int i = 0; i < kNumP; ++i)
        p[i] = apvts.getRawParameterValue (kIds[i]);
}

juce::AudioProcessorEditor* MidSideBalanceProcessor::createEditor()
{
    return new MidSideBalanceEditor (*this);
}

void MidSideBalanceProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    const double c = 1.0 - std::exp (-1.0 / (0.01 * fs));
    for (auto* s : { &sC, &sS, &sLow, &sHigh, &sPunch, &sMaster, &sBand })
        s->c = c;
    sC.snap (levelGain (p[pC]->load()));
    sS.snap (levelGain (p[pS]->load()));
    sLow.snap (p[pLow]->load() * 0.01);
    sHigh.snap (p[pHigh]->load() * 0.01);
    sPunch.snap (p[pPunch]->load() * 0.01);
    sMaster.snap (dsp::dbToGain (p[pMaster]->load()));
    sBand.snap (p[pLow]->load() != 0.0f || p[pHigh]->load() != 0.0f ? 1.0 : 0.0);
    xm.prepare (fs, 3);
    xs.prepare (fs, 3);
    lastLo = lastHi = -1.0f;
    detSq = fast = slow = trans = 0.0;
    detC = onePole (3.0, fs);
    fastA = onePole (0.5, fs);
    fastR = onePole (10.0, fs);
    slowA = onePole (25.0, fs);
    slowR = onePole (10.0, fs);
    transC = onePole (1.0, fs);
    correlation.prepare (fs, 300.0);
}

void MidSideBalanceProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return;
    const int n = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    const float lo = p[pXLo]->load(), hi = juce::jmax (p[pXHi]->load(), lo * 1.5f);
    if (lo != lastLo || hi != lastHi)
    {
        lastLo = lo;
        lastHi = hi;
        for (auto* x : { &xm, &xs })
        {
            x->setFrequency (0, lo);
            x->setFrequency (1, hi);
        }
    }
    sC.tgt = levelGain (p[pC]->load());
    sS.tgt = levelGain (p[pS]->load());
    sLow.tgt = p[pLow]->load() * 0.01;
    sHigh.tgt = p[pHigh]->load() * 0.01;
    sPunch.tgt = p[pPunch]->load() * 0.01;
    sMaster.tgt = dsp::dbToGain (p[pMaster]->load());
    sBand.tgt = p[pLow]->load() != 0.0f || p[pHigh]->load() != 0.0f ? 1.0 : 0.0;
    const bool mono = isMonoOn();

    for (int i = 0; i < n; ++i)
    {
        const double l = std::isfinite (L[i]) ? L[i] : 0.0, r = std::isfinite (R[i]) ? R[i] : 0.0;
        const double m = 0.5 * (l + r), s = 0.5 * (l - r);

        // transient detector: smoothed level, fast follower vs slow follower (same release)
        const double a = std::abs (m) + std::abs (s);
        detSq = detC * detSq + (1.0 - detC) * a * a;
        const double det = std::sqrt (detSq);
        fast = det > fast ? fastA * fast + (1.0 - fastA) * det : fastR * fast + (1.0 - fastR) * det;
        slow = det > slow ? slowA * slow + (1.0 - slowA) * det : slowR * slow + (1.0 - slowR) * det;
        const double tRaw = juce::jlimit (0.0, 1.0, (fast - slow) / (fast + 1.0e-5));
        trans = transC * trans + (1.0 - transC) * tRaw;

        const double pu = sPunch.next();
        const double gc = sC.next() * (1.0 - 0.5 * pu * (1.0 - trans)); // sustain: centre pulled back
        const double gs = sS.next() * (1.0 - pu * trans);               // transients: sides pulled out

        const double tl = sLow.next(), th = sHigh.next(), w = sBand.next();
        double mb[3], sb[3];
        xm.process (m, mb);
        xs.process (s, sb);
        // low / high: -1 keeps the band in the centre only, +1 makes it follow the side gain
        const double gMl = tl > 0.0 ? gc * (1.0 - tl) + gs * tl : gc, gSl = tl < 0.0 ? gs * (1.0 + tl) : gs;
        const double gMh = th > 0.0 ? gc * (1.0 - th) + gs * th : gc, gSh = th < 0.0 ? gs * (1.0 + th) : gs;
        const double mDirect = gc * m, sDirect = gs * s;
        const double mBands = gMl * mb[0] + gc * mb[1] + gMh * mb[2];
        const double sBands = gSl * sb[0] + gs * sb[1] + gSh * sb[2];
        const double mo = mDirect + w * (mBands - mDirect), so = sDirect + w * (sBands - sDirect);

        const double mg = sMaster.next();
        double ol = (mo + so) * mg, orr = (mo - so) * mg;
        if (mono)
            ol = orr = 0.5 * (ol + orr);
        ol = std::isfinite (ol) ? juce::jlimit (-32.0, 32.0, ol) : 0.0;
        orr = std::isfinite (orr) ? juce::jlimit (-32.0, 32.0, orr) : 0.0;
        L[i] = (float) ol;
        R[i] = (float) orr;
    }
    correlation.process (L, R, n);
    correlationOut.store ((float) correlation.get());
}
} // namespace ofx::midsidebalance
