#include "FilterProcessor.h"

#include "FilterEditor.h"
#include "FilterPresets.h"
#include "FilterStrings.h"

#include <ofx/dsp/TempoSync.h>

namespace ofx::filter
{
using namespace core;

namespace
{
    const juce::StringArray kDivisionNames { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1 bar" };
    constexpr double kHpfMin = 20.0, kLpfMax = 20000.0;

    double hash01 (long long n) noexcept
    {
        auto x = (uint64_t) n * 0x9E3779B97F4A7C15ull;
        x ^= x >> 29;
        x *= 0xBF58476D1CE4E5B9ull;
        x ^= x >> 32;
        return (double) (x & 0xFFFFFF) / (double) 0x7FFFFF - 1.0; // -1..1
    }
} // namespace

juce::AudioProcessor::BusesProperties FilterProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout FilterProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto pct = [&l] (const char* id, const char* name, float def = 0.0f) { l.add (makeFloat (id, name, linearRange (0.0f, 100.0f, 1.0f), def, "%", 0)); };
    auto amt = [&l] (const char* id, const char* name) { l.add (makeFloat (id, name, linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "%", 0)); };
    auto ms = [&l] (const char* id, const char* name, float lo, float hi, float def) { l.add (makeFloat (id, name, logRange (lo, hi), def, "ms", 0)); };

    l.add (makeChoice (ids::type, "Type", { "Low-pass", "High-pass", "Band-pass", "Notch", "Peak", "Comb", "Formant" }, kLowPass));
    l.add (makeChoice (ids::slope, "Slope", { "12 dB/oct", "24 dB/oct" }, 1));
    l.add (makeFloat (ids::cutoff, "Cutoff", logRange (20.0f, 20000.0f), 1000.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    pct (ids::resonance, "Resonance", 20.0f);
    pct (ids::drive, "Drive");
    l.add (makeFloat (ids::crush, "Bit Crush", linearRange (2.0f, 16.0f, 1.0f), 16.0f, "bit", 0));

    amt (ids::lfoAmt, "LFO to Cutoff");
    amt (ids::seqAmt, "Sequencer to Cutoff");
    amt (ids::envAmt, "Envelope to Cutoff");
    amt (ids::lfoRes, "LFO to Resonance");
    amt (ids::seqRes, "Sequencer to Resonance");
    amt (ids::envRes, "Envelope to Resonance");

    l.add (makeFloat (ids::lfoRate, "LFO Rate", logRange (0.02f, 20.0f), 1.0f, "Hz", 2));
    l.add (makeBool (ids::lfoSync, "LFO Sync", false));
    l.add (makeChoice (ids::lfoDiv, "LFO Division", kDivisionNames, 8));
    l.add (makeChoice (ids::lfoShape, "LFO Shape", { "Sine", "Triangle", "Saw", "Square", "Random" }, 0));
    l.add (makeFloat (ids::stereoPhase, "Stereo Phase", linearRange (0.0f, 180.0f, 1.0f), 0.0f, "deg", 0));

    l.add (makeFloat (ids::seqSteps, "Sequencer Steps", linearRange (1.0f, 16.0f, 1.0f), 8.0f, {}, 0));
    l.add (makeChoice (ids::seqRate, "Sequencer Rate", kDivisionNames, 5));
    pct (ids::seqSwing, "Sequencer Swing");
    ms (ids::seqSmooth, "Sequencer Smooth", 1.0f, 500.0f, 10.0f);
    for (int i = 0; i < 16; ++i)
    {
        static const float pattern[16] = { 1.0f, 0.0f, 0.6f, 0.2f, 0.8f, 0.0f, 0.4f, 0.3f, 1.0f, 0.1f, 0.5f, 0.0f, 0.9f, 0.2f, 0.7f, 0.3f };
        static const std::string names[16] = { "Step 1", "Step 2", "Step 3", "Step 4", "Step 5", "Step 6", "Step 7", "Step 8",
                                               "Step 9", "Step 10", "Step 11", "Step 12", "Step 13", "Step 14", "Step 15", "Step 16" };
        l.add (makeFloat (ids::step[i], names[i].c_str(), linearRange (0.0f, 1.0f, 0.01f), pattern[i], {}, 2));
    }

    ms (ids::envAttack, "Envelope Attack", 0.5f, 200.0f, 5.0f);
    ms (ids::envRelease, "Envelope Release", 5.0f, 2000.0f, 150.0f);
    pct (ids::envSens, "Envelope Sensitivity", 50.0f);

    l.add (makeBool (ids::delayOn, "Delay On", false));
    l.add (makeBool (ids::delaySync, "Delay Sync", true));
    l.add (makeFloat (ids::delayTime, "Delay Time", logRange (10.0f, 2000.0f), 350.0f, "ms", 0));
    l.add (makeChoice (ids::delayDiv, "Delay Division", kDivisionNames, 6));
    pct (ids::delayFeedback, "Delay Feedback", 40.0f);
    pct (ids::delayMix, "Delay Mix", 30.0f);
    l.add (makeChoice (ids::route, "Routing", { "Filter to Delay", "Delay to Filter" }, kFilterFirst));

    pct (ids::mix, "Mix", 100.0f);
    l.add (makeFloat (ids::outGain, "Output Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    for (const char* id : { ids::hpfL, ids::hpfR })
        l.add (makeFloat (id, id == ids::hpfL ? "High-pass L" : "High-pass R", logRange (kHpfMin, 1000.0f), kHpfMin, {}, 0,
                          [] (float v, int) { return v <= 20.5f ? juce::String ("Off") : formatFrequency (v); }, [] (const juce::String& t) { return t.containsIgnoreCase ("off") ? 20.0f : parseFrequency (t); }));
    for (const char* id : { ids::lpfL, ids::lpfR })
        l.add (makeFloat (id, id == ids::lpfL ? "Low-pass L" : "Low-pass R", logRange (1000.0f, kLpfMax), kLpfMax, {}, 0,
                          [] (float v, int) { return v >= 19500.0f ? juce::String ("Off") : formatFrequency (v); }, [] (const juce::String& t) { return t.containsIgnoreCase ("off") ? 20000.0f : parseFrequency (t); }));
    l.add (makeBool (ids::link, "Link L/R", true));
    return l;
}

FilterProcessor::FilterProcessor()
    : OfxProcessor (makeBuses(), "Filter", createLayout()),
      presets (apvts, "Filter", makeFactoryPresets())
{
    registerStrings();
    typeP = get (ids::type); slopeP = get (ids::slope); cutoffP = get (ids::cutoff); resP = get (ids::resonance);
    driveP = get (ids::drive); crushP = get (ids::crush); lfoAmtP = get (ids::lfoAmt); seqAmtP = get (ids::seqAmt);
    envAmtP = get (ids::envAmt); lfoResP = get (ids::lfoRes); seqResP = get (ids::seqRes); envResP = get (ids::envRes);
    lfoRateP = get (ids::lfoRate); lfoSyncP = get (ids::lfoSync); lfoDivP = get (ids::lfoDiv); lfoShapeP = get (ids::lfoShape);
    stereoPhaseP = get (ids::stereoPhase); seqStepsP = get (ids::seqSteps); seqRateP = get (ids::seqRate);
    seqSwingP = get (ids::seqSwing); seqSmoothP = get (ids::seqSmooth); envAttackP = get (ids::envAttack);
    envReleaseP = get (ids::envRelease); envSensP = get (ids::envSens); delayOnP = get (ids::delayOn);
    delaySyncP = get (ids::delaySync); delayTimeP = get (ids::delayTime); delayDivP = get (ids::delayDiv);
    delayFbP = get (ids::delayFeedback); delayMixP = get (ids::delayMix); routeP = get (ids::route); mixP = get (ids::mix);
    outGainP = get (ids::outGain); hpfLP = get (ids::hpfL); hpfRP = get (ids::hpfR); lpfLP = get (ids::lpfL);
    lpfRP = get (ids::lpfR); linkP = get (ids::link);
    for (int i = 0; i < 16; ++i)
        stepP[(size_t) i] = get (ids::step[i]);
    modCutoff[0].store (1000.0f);
    modCutoff[1].store (1000.0f);
}

juce::AudioProcessorEditor* FilterProcessor::createEditor()
{
    return new FilterEditor (*this);
}

double FilterProcessor::lfoValue (int shape, double phase) const noexcept
{
    const double cyc = std::floor (phase);
    const double p = phase - cyc;
    switch (shape)
    {
        case 0: return std::sin (ofx::dsp::kTwoPi * p);
        case 1: return 1.0 - 4.0 * std::abs (p - 0.5) ; // triangle starting at +... (peak at 0)
        case 2: return 2.0 * p - 1.0;
        case 3: return p < 0.5 ? 1.0 : -1.0;
        default: return hash01 ((long long) cyc);
    }
}

double FilterProcessor::delayStep (int c, double v) noexcept
{
    const double d = delay[c].read (std::max (0.0, delaySamples - 1.0));
    delay[c].write (v + limitFeedback (fbSm * d));
    delay[c].advance();
    return v + dmixSm * d;
}

void FilterProcessor::resetDsp() noexcept
{
    for (auto& f : filter)
        f.reset();
    for (auto& u : util)
    {
        u.hp.reset();
        u.lp.reset();
    }
    for (auto& d : delay)
        d.reset();
    envDetect = env = 0.0;
    fbSm = dmixSm = 0.0;
}

void FilterProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    sampleRateValue.store (sampleRate);
    for (auto& f : filter)
        f.prepare (sampleRate);
    for (auto& d : delay)
    {
        d.prepare ((int) (2.2 * sampleRate) + 8);
        d.setInterpolation (ofx::dsp::FractionalDelay::Interpolation::Hermite);
    }
    cutoffSmooth = cutoffP->load();
    resSmooth = resP->load() * 0.01;
    seqSmoothed = stepP[0]->load();
    delaySamples = 0.35 * sampleRate;
    freePpq = 0.0;
    lfoPhaseFree = 0.0;
    tick = 0;
    gainCur = ofx::dsp::dbToGain (outGainP->load());
    lastCycle[0] = lastCycle[1] = -1;
    resetDsp();
}

void FilterProcessor::onHostReset() noexcept
{
    resetDsp();
}

void FilterProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && channels == 2;
    const int work = mono ? 1 : channels;

    // ---- parameters (read once per block)
    const int type = juce::jlimit (0, 6, (int) std::lround (typeP->load()));
    const bool steep = slopeP->load() > 0.5f;
    const double baseCutoff = cutoffP->load(), baseRes = resP->load() * 0.01, drive = driveP->load() * 0.01, crush = crushP->load();
    const double lfoAmt = lfoAmtP->load() * 0.01, seqAmt = seqAmtP->load() * 0.01, envAmt = envAmtP->load() * 0.01;
    const double lfoRes = lfoResP->load() * 0.01, seqRes = seqResP->load() * 0.01, envRes = envResP->load() * 0.01;
    const bool lfoSync = lfoSyncP->load() > 0.5f;
    const double lfoRate = lfoRateP->load(), lfoDivBeats = divisionBeats ((int) std::lround (lfoDivP->load()));
    const int lfoShape = juce::jlimit (0, 4, (int) std::lround (lfoShapeP->load()));
    const double stereoPhase = stereoPhaseP->load() / 360.0;
    const int seqSteps = juce::jlimit (1, 16, (int) std::lround (seqStepsP->load()));
    const double seqBeats = divisionBeats ((int) std::lround (seqRateP->load())), swing = seqSwingP->load() * 0.0075;
    const double seqSmoothMs = seqSmoothP->load();
    const double tickSec = (double) kControlRate / fs;
    const double seqSmoothA = 1.0 - std::exp (-tickSec / (0.001 * std::max (0.5, seqSmoothMs)));
    const double cutoffA = 1.0 - std::exp (-tickSec / 0.004);
    const double envAtkA = 1.0 - std::exp (-1.0 / (0.001 * envAttackP->load() * fs));
    const double envRelA = 1.0 - std::exp (-1.0 / (0.001 * envReleaseP->load() * fs));
    const double envGain = 1.0 + 19.0 * envSensP->load() * 0.01;
    const bool delayOn = delayOnP->load() > 0.5f;
    const bool delayFirst = routeP->load() > 0.5f;
    const double fbTarget = delayOn ? std::min (0.95, delayFbP->load() * 0.01) : 0.0;
    const double dmixTarget = delayOn ? delayMixP->load() * 0.01 : 0.0;
    const double mix = mixP->load() * 0.01;
    const double gainTarget = ofx::dsp::dbToGain (outGainP->load());
    const bool link = linkP->load() > 0.5f;

    const auto tempo = ofx::dsp::readHostTempo (getPlayHead());
    const bool useHost = tempo.hasPpq && tempo.playing;
    const double ppqPerSample = tempo.bpm / 60.0 / fs;
    const double ppq0 = useHost ? tempo.ppq : freePpq;
    double delayTarget = delaySyncP->load() > 0.5f ? ofx::dsp::beatsToSamples (tempo.bpm, divisionBeats ((int) std::lround (delayDivP->load())), fs)
                                                  : delayTimeP->load() * 0.001 * fs;
    delayTarget = std::clamp (delayTarget, 2.0, 2.0 * fs);
    const double delayA = 1.0 - std::exp (-tickSec / 0.05);

    // utility filters
    const double hpfHz[2] = { hpfLP->load(), link ? hpfLP->load() : hpfRP->load() };
    const double lpfHz[2] = { lpfLP->load(), link ? lpfLP->load() : lpfRP->load() };
    for (int c = 0; c < 2; ++c)
    {
        util[c].hpOn = hpfHz[c] > 20.5;
        util[c].lpOn = lpfHz[c] < 19500.0;
        if (util[c].hpOn) util[c].hp.set (fs, hpfHz[c], 1.4142135623730951);
        if (util[c].lpOn) util[c].lp.set (fs, std::min (lpfHz[c], 0.45 * fs), 1.4142135623730951);
    }

    double lfoNow[2] = { 0.0, 0.0 };
    float peak[2] = { 0.0f, 0.0f };
    bool bad = false;

    for (int i = 0; i < n; ++i)
    {
        double in[2];
        for (int c = 0; c < 2; ++c)
        {
            double v = buffer.getSample (juce::jmin (c, channels - 1), i);
            in[c] = std::isfinite (v) ? v : 0.0;
        }
        if (mono)
            in[0] = 0.5 * (in[0] + in[1]);

        // envelope follower on the (summed) input
        {
            const double a = std::abs (mono ? in[0] : 0.5 * (in[0] + in[1]));
            envDetect += (a > envDetect ? envAtkA : envRelA) * (a - envDetect);
            envDetect = ofx::dsp::flushTiny (envDetect);
        }

        if (tick == 0)
        {
            const double ppq = ppq0 + (double) i * ppqPerSample;
            const int stepIdx = stepIndexAt (ppq, seqBeats, seqSteps, swing);
            seqSmoothed += seqSmoothA * ((double) stepP[(size_t) stepIdx]->load() - seqSmoothed);
            if (std::abs (seqSmoothed - (double) stepP[(size_t) stepIdx]->load()) < 1.0e-4)
                seqSmoothed = stepP[(size_t) stepIdx]->load();
            curStep.store (stepIdx);
            const double e = std::clamp (envDetect * envGain, 0.0, 1.0);
            const double lfoPh = lfoSync ? ppq / lfoDivBeats : lfoPhaseFree;
            cutoffSmooth = std::exp (std::log (cutoffSmooth) + cutoffA * (std::log (baseCutoff) - std::log (cutoffSmooth)));
            resSmooth += cutoffA * (baseRes - resSmooth);
            delaySamples += delayA * (delayTarget - delaySamples);
            fbSm += cutoffA * (fbTarget - fbSm);
            dmixSm += cutoffA * (dmixTarget - dmixSm);
            for (int c = 0; c < work; ++c)
            {
                const double ph = lfoPh + (c == 1 ? stereoPhase : 0.0);
                lfoNow[c] = lfoValue (lfoShape, ph);
                const double oct = 4.0 * (lfoAmt * lfoNow[c] + seqAmt * seqSmoothed + envAmt * e);
                const double cut = std::clamp (cutoffSmooth * std::exp2 (oct), 20.0, 20000.0);
                const double res = std::clamp (resSmooth + lfoRes * lfoNow[c] + seqRes * seqSmoothed + envRes * e, 0.0, 1.0);
                fp[c].type = type;
                fp[c].steep = steep;
                fp[c].cutoff = cut;
                fp[c].res = res;
                fp[c].drive = drive;
                fp[c].crushBits = crush;
                filter[c].set (fp[c]);
                modCutoff[(size_t) c].store ((float) cut);
                if (c == 0)
                    modRes.store ((float) res);
            }
            if (work == 1)
                modCutoff[1].store (modCutoff[0].load());
            lfoPhaseFree += lfoRate * tickSec;
            lfoPhaseFree -= std::floor (lfoPhaseFree);
        }
        tick = (tick + 1) % kControlRate;

        double out[2] = { 0.0, 0.0 };
        for (int c = 0; c < work; ++c)
        {
            double x = in[c];
            const double dry = x;
            if (util[c].hpOn) { double b, l; util[c].hp.tick (x, b, l); x = x - util[c].hp.getK() * b - l; }
            if (util[c].lpOn) { double b, l; util[c].lp.tick (x, b, l); x = l; }
            double y;
            if (delayFirst)
            {
                y = delayStep (c, x);
                y = filter[c].process (y);
            }
            else
            {
                y = filter[c].process (x);
                y = delayStep (c, y);
            }
            out[c] = dry + mix * (y - dry);
        }
        gainCur += (gainTarget - gainCur) * 0.002;
        if (mono)
            out[1] = out[0];
        for (int c = 0; c < channels; ++c)
        {
            const double v = softBound (out[c] * gainCur);
            if (! std::isfinite (v))
                bad = true;
            buffer.setSample (c, i, (float) v);
            peak[c] = juce::jmax (peak[c], std::abs ((float) v));
        }
    }
    if (! useHost)
        freePpq = ppq0 + (double) n * ppqPerSample;

    if (bad)
    {
        resetDsp();
        buffer.clear();
        return;
    }
    meters.holdMax (kMeterOutL, (float) ofx::dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) ofx::dsp::gainToDb (peak[1]));
}
} // namespace ofx::filter
