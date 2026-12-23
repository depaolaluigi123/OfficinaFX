#include "InductorEQProcessor.h"

#include "InductorEQEditor.h"
#include "InductorEQPresets.h"
#include "InductorEQStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::inductoreq
{
using namespace core;

juce::AudioProcessor::BusesProperties InductorEQProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout InductorEQProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto gain = [&l] (const char* id, const char* name, float lim) { l.add (makeFloat (id, name, linearRange (-lim, lim, 0.5f), 0.0f, "dB", 1)); };
    auto steps = [&l] (const char* id, const char* name, const std::vector<float>& list, int def) { l.add (eqkit::makeSteppedFreq (id, name, list, def)); };

    l.add (makeChoice (ids::model, "Model", { "Three-band", "Four-band", "Mastering", "Tube Shelf" }, kThreeBand));
    l.add (makeFloat (ids::preampDrive, "Preamp Drive", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeBool (ids::preampOn, "Preamp On", true));
    l.add (makeBool (ids::phase, "Phase Invert", false));
    l.add (makeFloat (ids::inGain, "Input Gain", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::outGain, "Output Gain", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::noise, "Noise", false));

    steps (ids::hpf3, "3B High-pass", hpfSteps(), 0);
    steps (ids::lf3Freq, "3B Low Frequency", lf3Steps(), 1);
    gain (ids::lf3Gain, "3B Low Gain", 16.0f);
    steps (ids::mf3Freq, "3B Mid Frequency", mf3Steps(), 3);
    gain (ids::mf3Gain, "3B Mid Gain", 18.0f);
    gain (ids::hf3Gain, "3B High Gain", 16.0f);

    steps (ids::hpf4, "4B High-pass", hpfSteps(), 0);
    steps (ids::lf4Freq, "4B Low Frequency", lf3Steps(), 1);
    gain (ids::lf4Gain, "4B Low Gain", 16.0f);
    steps (ids::lmf4Freq, "4B Low-Mid Frequency", lmf4Steps(), 4);
    gain (ids::lmf4Gain, "4B Low-Mid Gain", 16.0f);
    l.add (makeBool (ids::lmf4HiQ, "4B Low-Mid High Q", false));
    steps (ids::hmf4Freq, "4B High-Mid Frequency", hmf4Steps(), 3);
    gain (ids::hmf4Gain, "4B High-Mid Gain", 16.0f);
    l.add (makeBool (ids::hmf4HiQ, "4B High-Mid High Q", false));
    gain (ids::hf4Gain, "4B High Gain", 16.0f);
    steps (ids::lpf4, "4B Low-pass", lpfSteps(), 0);

    l.add (makeChoice (ids::stereoMode, "Stereo Mode", { "Linked", "L/R", "M/S" }, kLinked));
    const char* mf[3] = { ids::mbFreq, ids::mtFreq, ids::mxFreq };
    const char* mg[3] = { ids::mbGain, ids::mtGain, ids::mxGain };
    const char* mgb[3] = { ids::mbGainB, ids::mtGainB, ids::mxGainB };
    const char* mw[3] = { ids::mbWidth, ids::mtWidth, ids::mxWidth };
    const char* mb[3] = { ids::mbBell, ids::mtBell, ids::mxBell };
    const char* names[3] = { "Bass", "Treble", "Top" };
    const std::vector<float>* lists[3] = { &massBassSteps(), &massTrebleSteps(), &massTopSteps() };
    const int defs[3] = { 2, 2, 3 };
    for (int b = 0; b < 3; ++b)
    {
        const juce::String n = juce::String ("Mastering ") + names[b];
        steps (mf[b], (n + " Frequency").toRawUTF8(), *lists[b], defs[b]);
        gain (mg[b], (n + " Gain").toRawUTF8(), 10.0f);
        gain (mgb[b], (n + " Gain B").toRawUTF8(), 10.0f);
        l.add (makeChoice (mw[b], (n + " Width").toRawUTF8(), { "Narrow", "Medium", "Wide" }, kMedium));
        l.add (makeBool (mb[b], (n + " Bell").toRawUTF8(), false));
    }

    steps (ids::tlFreq, "Tube Low Frequency", tubeLowSteps(), 2);
    l.add (makeFloat (ids::tlBoost, "Tube Low Boost", linearRange (0.0f, 12.0f, 0.5f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::tlCut, "Tube Low Cut", linearRange (0.0f, 12.0f, 0.5f), 0.0f, "dB", 1));
    steps (ids::tmFreq, "Tube Mid Frequency", tubeMidSteps(), 3);
    gain (ids::tmGain, "Tube Mid Gain", 10.0f);
    steps (ids::thFreq, "Tube High Frequency", tubeHighSteps(), 2);
    gain (ids::thGain, "Tube High Gain", 12.0f);
    return l;
}

InductorEQProcessor::InductorEQProcessor()
    : OfxProcessor (makeBuses(), "InductorEQ", createLayout()),
      presets (apvts, "InductorEQ", makeFactoryPresets())
{
    registerStrings();
    modelP = get (ids::model); driveP = get (ids::preampDrive); preampOnP = get (ids::preampOn); phaseP = get (ids::phase);
    inP = get (ids::inGain); outP = get (ids::outGain); noiseP = get (ids::noise); stereoP = get (ids::stereoMode);
    hpf3P = get (ids::hpf3); lf3FreqP = get (ids::lf3Freq); lf3GainP = get (ids::lf3Gain); mf3FreqP = get (ids::mf3Freq);
    mf3GainP = get (ids::mf3Gain); hf3GainP = get (ids::hf3Gain);
    hpf4P = get (ids::hpf4); lf4FreqP = get (ids::lf4Freq); lf4GainP = get (ids::lf4Gain); lmfFreqP = get (ids::lmf4Freq);
    lmfGainP = get (ids::lmf4Gain); lmfQP = get (ids::lmf4HiQ); hmfFreqP = get (ids::hmf4Freq); hmfGainP = get (ids::hmf4Gain);
    hmfQP = get (ids::hmf4HiQ); hf4GainP = get (ids::hf4Gain); lpf4P = get (ids::lpf4);
    const char* mf[3] = { ids::mbFreq, ids::mtFreq, ids::mxFreq };
    const char* mg[3] = { ids::mbGain, ids::mtGain, ids::mxGain };
    const char* mgb[3] = { ids::mbGainB, ids::mtGainB, ids::mxGainB };
    const char* mw[3] = { ids::mbWidth, ids::mtWidth, ids::mxWidth };
    const char* mb[3] = { ids::mbBell, ids::mtBell, ids::mxBell };
    for (int b = 0; b < 3; ++b)
    {
        mFreqP[b] = get (mf[b]); mGainP[b] = get (mg[b]); mGainBP[b] = get (mgb[b]); mWidthP[b] = get (mw[b]); mBellP[b] = get (mb[b]);
    }
    tlFreqP = get (ids::tlFreq); tlBoostP = get (ids::tlBoost); tlCutP = get (ids::tlCut); tmFreqP = get (ids::tmFreq);
    tmGainP = get (ids::tmGain); thFreqP = get (ids::thFreq); thGainP = get (ids::thGain);
}

juce::AudioProcessorEditor* InductorEQProcessor::createEditor()
{
    return new InductorEQEditor (*this);
}

void InductorEQProcessor::readSettings (Settings& s) const noexcept
{
    s.model = juce::jlimit (0, 3, (int) std::lround (modelP->load()));
    s.stereoMode = juce::jlimit (0, 2, (int) std::lround (stereoP->load()));
    if (s.model == kThreeBand)
    {
        s.hpf = hpf3P->load(); s.lfFreq = lf3FreqP->load(); s.lfGain = lf3GainP->load();
        s.mfFreq = mf3FreqP->load(); s.mfGain = mf3GainP->load(); s.hfGain = hf3GainP->load();
    }
    else if (s.model == kFourBand)
    {
        s.hpf = hpf4P->load(); s.lpf = lpf4P->load(); s.lfFreq = lf4FreqP->load(); s.lfGain = lf4GainP->load();
        s.lmfFreq = lmfFreqP->load(); s.lmfGain = lmfGainP->load(); s.lmfHiQ = lmfQP->load() > 0.5f;
        s.hmfFreq = hmfFreqP->load(); s.hmfGain = hmfGainP->load(); s.hmfHiQ = hmfQP->load() > 0.5f;
        s.hfGain = hf4GainP->load();
    }
    else if (s.model == kMastering)
    {
        for (int b = 0; b < 3; ++b)
        {
            s.mFreq[b] = mFreqP[b]->load(); s.mGain[b] = mGainP[b]->load(); s.mGainB[b] = mGainBP[b]->load();
            s.mWidth[b] = juce::jlimit (0, 2, (int) std::lround (mWidthP[b]->load())); s.mBell[b] = mBellP[b]->load() > 0.5f;
        }
    }
    else
    {
        s.tlFreq = tlFreqP->load(); s.tlBoost = tlBoostP->load(); s.tlCut = tlCutP->load();
        s.tmFreq = tmFreqP->load(); s.tmGain = tmGainP->load(); s.thFreq = thFreqP->load(); s.thGain = thGainP->load();
    }
}

void InductorEQProcessor::resetDsp() noexcept
{
    for (auto& ch : stage)
        for (auto& s : ch)
            s.reset();
    sat.reset();
}

void InductorEQProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    sampleRateValue.store (sampleRate);
    smooth = 1.0 - std::exp (-1.0 / (0.005 * sampleRate));
    for (auto& ch : stage)
        for (auto& s : ch)
            s.prepare (sampleRate);
    sat.prepare (sampleRate);
    sat.setEmphasis (0.7);
    inCur = dsp::dbToGain (inP->load());
    outCur = dsp::dbToGain (outP->load()) * (phaseP->load() > 0.5f ? -1.0 : 1.0);
    lastModel = -1;
    resetDsp();
}

void InductorEQProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && channels == 2;
    const int work = mono ? 1 : channels;

    Settings s;
    readSettings (s);
    const bool tube = s.model == kTubeShelf;
    sat.setAsymmetry (tube ? 0.6 : 0.15);
    sat.setDrive (preampOnP->load() > 0.5f ? (double) driveP->load() * 0.01 : 0.0, 1.6);
    const bool ms = s.model == kMastering && s.stereoMode == kMidSide && ! mono;
    eqkit::Spec specs[2][kStages];
    makeSpecs (s, 0, specs[0]);
    makeSpecs (s, 1, specs[1]);
    const double inTarget = dsp::dbToGain (inP->load());
    const double outTarget = dsp::dbToGain (outP->load()) * (phaseP->load() > 0.5f ? -1.0 : 1.0);
    const bool noiseOn = noiseP->load() > 0.5f;

    float peak[2] = { 0.0f, 0.0f };
    double x[2][kChunk];
    bool bad = false;
    for (int pos = 0; pos < n; pos += kChunk)
    {
        const int m = juce::jmin (kChunk, n - pos);
        for (int i = 0; i < m; ++i)
        {
            double l = buffer.getSample (0, pos + i), r = channels > 1 ? (double) buffer.getSample (1, pos + i) : l;
            if (! std::isfinite (l)) l = 0.0;
            if (! std::isfinite (r)) r = 0.0;
            inCur += (inTarget - inCur) * smooth;
            l *= inCur;
            r *= inCur;
            if (mono)
                x[0][i] = sat.process (0.5 * (l + r), 0);
            else
            {
                x[0][i] = sat.process (l, 0);
                x[1][i] = sat.process (r, 1);
            }
        }
        if (ms)
            for (int i = 0; i < m; ++i)
            {
                const double a = x[0][i], b = x[1][i];
                x[0][i] = 0.5 * (a + b);
                x[1][i] = 0.5 * (a - b);
            }
        for (int c = 0; c < work; ++c)
            for (int k = 0; k < kStages; ++k)
            {
                stage[c][k].setTarget (specs[mono ? 0 : c][k]);
                stage[c][k].advance (m);
                stage[c][k].process (x[c], m);
            }
        if (ms)
            for (int i = 0; i < m; ++i)
            {
                const double a = x[0][i], b = x[1][i];
                x[0][i] = a + b;
                x[1][i] = a - b;
            }
        for (int i = 0; i < m; ++i)
        {
            outCur += (outTarget - outCur) * smooth;
            double y[2] = { 0.0, 0.0 };
            for (int c = 0; c < work; ++c)
            {
                double v = x[c][i];
                if (noiseOn)
                    v += hiss[c].next();
                y[c] = eqkit::softBound (v * outCur);
                if (! std::isfinite (y[c]))
                    bad = true;
            }
            if (mono)
                y[1] = y[0];
            for (int c = 0; c < channels; ++c)
            {
                buffer.setSample (c, pos + i, (float) y[c]);
                peak[c] = juce::jmax (peak[c], std::abs ((float) y[c]));
            }
        }
    }
    if (bad)
    {
        resetDsp();
        buffer.clear();
        return;
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::inductoreq
