#include "SoundGeneratorProcessor.h"

#include "SoundGeneratorEditor.h"
#include "SoundGeneratorPresets.h"
#include "SoundGeneratorStrings.h"

#include <algorithm>
#include <cmath>

namespace ofx::soundgenerator
{
using namespace core;

namespace
{
    constexpr double kRampSeconds = 0.020;     // on/off, input, channels, level, frequency
    constexpr double kSwitchSeconds = 0.010;   // signal change: down, switch, up
    constexpr double kSweepFadeSeconds = 0.010;
    constexpr double kSqrtHalf = 0.7071067811865476;
    constexpr double kTone1 = 0.8, kTone2 = 0.2; // two tones, 4 : 1, the sum peaks at the level
    constexpr double kOutputLimit = 32.0;

    double sanitiseInput (float v) noexcept
    {
        if (! (std::abs (v) <= (float) kOutputLimit))
            return std::isnan (v) ? 0.0 : (v > 0.0f ? kOutputLimit : -kOutputLimit);
        return (double) v;
    }

    double clampOutput (double v) noexcept
    {
        if (! (std::abs (v) <= kOutputLimit))
            return std::isnan (v) ? 0.0 : (v > 0.0 ? kOutputLimit : -kOutputLimit);
        return v;
    }
} // namespace

juce::AudioProcessor::BusesProperties SoundGeneratorProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout SoundGeneratorProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeBool (ids::on, "On", false));
    l.add (makeChoice (ids::signal, "Signal",
                       { "Sine", "Square", "Triangle", "Saw", "White Noise", "Pink Noise", "Brown Noise", "Sweep",
                         "Impulses", "Two Tones" },
                       kSine));
    l.add (makeFloat (ids::frequency, "Frequency", logRange (10.0f, 20000.0f), 1000.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); },
                      [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::frequency2, "Frequency 2", logRange (10.0f, 20000.0f), 7000.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); },
                      [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::level, "Level", linearRange (-60.0f, 0.0f, 0.1f), -20.0f, "dB", 1));
    l.add (makeChoice (ids::channels, "Channels", { "Both", "Left", "Right", "Opposite" }, kBoth));
    l.add (makeFloat (ids::sweepStart, "Sweep start", logRange (10.0f, 20000.0f), 20.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); },
                      [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::sweepEnd, "Sweep end", logRange (10.0f, 20000.0f), 20000.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); },
                      [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::sweepTime, "Sweep time", logRange (0.5f, 60.0f), 10.0f, "s", 1));
    l.add (makeBool (ids::sweepLoop, "Sweep loop", false));
    l.add (makeFloat (ids::impulseRate, "Impulse rate", logRange (0.5f, 20.0f), 2.0f, "Hz", 1));
    l.add (makeBool (ids::addInput, "Add input", false));
    return l;
}

SoundGeneratorProcessor::SoundGeneratorProcessor()
    : OfxProcessor (makeBuses(), "SoundGenerator", createLayout()),
      presets (apvts, "SoundGenerator", makeFactoryPresets())
{
    registerStrings();
    presets.setExcludedIds ({ "mono", "bypass", ids::on });
    pOn = apvts.getRawParameterValue (ids::on);
    pSignal = apvts.getRawParameterValue (ids::signal);
    pFreq = apvts.getRawParameterValue (ids::frequency);
    pFreq2 = apvts.getRawParameterValue (ids::frequency2);
    pLevel = apvts.getRawParameterValue (ids::level);
    pChannels = apvts.getRawParameterValue (ids::channels);
    pSweepStart = apvts.getRawParameterValue (ids::sweepStart);
    pSweepEnd = apvts.getRawParameterValue (ids::sweepEnd);
    pSweepTime = apvts.getRawParameterValue (ids::sweepTime);
    pSweepLoop = apvts.getRawParameterValue (ids::sweepLoop);
    pRate = apvts.getRawParameterValue (ids::impulseRate);
    pAddInput = apvts.getRawParameterValue (ids::addInput);
}

juce::AudioProcessorEditor* SoundGeneratorProcessor::createEditor()
{
    return new SoundGeneratorEditor (*this);
}

void SoundGeneratorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // The generator never starts on: the flag is cleared in the saved data itself, before anything is applied, so that
    // not even one block can run with it.
    bool done = false;
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            for (auto* e : xml->getChildIterator())
                if (e->getStringAttribute ("id") == ids::on)
                    e->setAttribute ("value", 0.0);
            juce::MemoryBlock block;
            copyXmlToBinary (*xml, block);
            OfxProcessor::setStateInformation (block.getData(), (int) block.getSize());
            done = true;
        }
    if (! done)
        OfxProcessor::setStateInformation (data, sizeInBytes);
    if (auto* p = apvts.getParameter (ids::on))
        if (p->getValue() != 0.0f)
            p->setValueNotifyingHost (0.0f);
}

SoundGeneratorProcessor::Params SoundGeneratorProcessor::readParams() const noexcept
{
    Params p;
    p.on = pOn->load() > 0.5f;
    p.loop = pSweepLoop->load() > 0.5f;
    p.addInput = pAddInput->load() > 0.5f;
    p.mono = isMonoOn();
    p.signal = std::clamp ((int) std::lround ((double) pSignal->load()), 0, (int) kNumSignals - 1);
    p.channels = std::clamp ((int) std::lround ((double) pChannels->load()), 0, (int) kNumChannelModes - 1);
    const double fmax = 0.49 * fs;
    p.f1 = std::clamp ((double) pFreq->load(), 10.0, fmax);
    p.f2 = std::clamp ((double) pFreq2->load(), 10.0, fmax);
    p.level = std::clamp ((double) pLevel->load(), -60.0, 0.0);
    p.sweepStart = std::clamp ((double) pSweepStart->load(), 10.0, fmax);
    p.sweepEnd = std::clamp ((double) pSweepEnd->load(), 10.0, fmax);
    p.sweepTime = std::clamp ((double) pSweepTime->load(), 0.5, 60.0);
    p.rate = std::clamp ((double) pRate->load(), 0.5, 20.0);
    return p;
}

// ------------------------------------------------------------------------------------------ prepare
void SoundGeneratorProcessor::reseedNoise() noexcept
{
    const std::uint64_t s = (std::uint64_t) seedUsed;
    whiteSrc.seed (s * 3u + 1u);
    pinkSrc.seed (s * 3u + 2u);
    brownSrc.seed (s * 3u + 3u);
}

void SoundGeneratorProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    rampSamples = std::max (1, (int) std::lround (kRampSeconds * fs));
    fadeSamples = std::max (1, (int) std::lround (kSwitchSeconds * fs));
    tables.build (fs);
    pink.design (fs);
    brown.design (fs);
    osc.prepare (&tables, fs);
    seedUsed = noiseSeed.load();
    reseedNoise();

    const Params p = readParams();
    wasOn = false;
    fading = false;
    restartRequested = false;
    genG.setCurrent (0.0);
    inG.setCurrent (1.0);
    swG.setCurrent (1.0);
    curSignal = targetSignal = p.signal;
    chL.setCurrent (1.0);
    chR.setCurrent (1.0);
    resetSignal (p);
    setLatencySamples (0);
}

void SoundGeneratorProcessor::resetSignal (const Params& p) noexcept
{
    phase1 = phase2 = 0.0;
    sweepN = 0;
    sweepPhase = 0.0;
    sweepDone = false;
    impulseAcc = 1.0;
    pink.reset();
    brown.reset();
    f1r.setCurrent (p.f1);
    f2r.setCurrent (p.f2);
    amp.setCurrent (dsp::dbToGain (p.level));
    osc.reset (p.f1);
}

void SoundGeneratorProcessor::resetAllState() noexcept
{
    const Params p = readParams();
    resetSignal (p);
    swG.setCurrent (1.0);
    fading = false;
    restartRequested = false;
    reseedNoise();
}

bool SoundGeneratorProcessor::stateIsFinite() const noexcept
{
    return pink.isFinite() && brown.isFinite() && std::isfinite (phase1) && std::isfinite (phase2)
           && std::isfinite (sweepPhase) && std::isfinite (impulseAcc) && std::isfinite (genG.cur)
           && std::isfinite (inG.cur) && std::isfinite (amp.cur);
}

// ------------------------------------------------------------------------------------------ generators
double SoundGeneratorProcessor::nextSweep (double a) noexcept
{
    if (sweepDone)
        return 0.0;
    const double total = blockSweepTime * fs;        // samples of one pass
    const double dp = 1.0 / total;
    const double c = std::log (blockSweepEnd / blockSweepStart);
    const double p = (double) sweepN * dp;
    const double ts = (double) sweepN / fs, tr = blockSweepTime - ts;
    double env = 1.0;
    if (ts < kSweepFadeSeconds)
        env = 0.5 * (1.0 - std::cos (dsp::kPi * ts / kSweepFadeSeconds));
    if (tr < kSweepFadeSeconds)
        env *= 0.5 * (1.0 - std::cos (dsp::kPi * std::max (0.0, tr) / kSweepFadeSeconds));
    const double out = a * env * std::sin (dsp::kTwoPi * sweepPhase);

    // exact increment of the phase (in cycles) of f (p) = start * exp (c p): the integral over one sample
    const double x = 0.5 * c * dp;
    const double inc = blockSweepStart * blockSweepTime * dp * std::exp (c * (p + 0.5 * dp)) * (1.0 + x * x / 6.0);
    sweepPhase += inc;
    sweepPhase -= std::floor (sweepPhase);
    if ((double) ++sweepN >= total)
    {
        if (blockLoop)
            sweepN = 0;
        else
            sweepDone = true;
    }
    return out;
}

double SoundGeneratorProcessor::nextGenerated (double a) noexcept
{
    switch (curSignal)
    {
        case kSine:
        {
            const double f = f1r.next();
            const double v = std::sin (dsp::kTwoPi * phase1);
            phase1 += f / fs;
            phase1 -= std::floor (phase1);
            return a * v;
        }
        case kSquare: return a * osc.next (Wave::Square, f1r.next());
        case kTriangle: return a * osc.next (Wave::Triangle, f1r.next());
        case kSaw: return a * osc.next (Wave::Saw, f1r.next());
        case kTwoTones:
        {
            const double fa = f1r.next(), fb = f2r.next();
            const double v = kTone1 * std::sin (dsp::kTwoPi * phase1) + kTone2 * std::sin (dsp::kTwoPi * phase2);
            phase1 += fa / fs;
            phase1 -= std::floor (phase1);
            phase2 += fb / fs;
            phase2 -= std::floor (phase2);
            return a * v;
        }
        case kWhiteNoise: return std::clamp (a * kSqrtHalf * whiteSrc.next(), -1.0, 1.0);
        case kPinkNoise: return std::clamp (a * kSqrtHalf * pink.process (pinkSrc.next()), -1.0, 1.0);
        case kBrownNoise: return std::clamp (a * kSqrtHalf * brown.process (brownSrc.next()), -1.0, 1.0);
        case kSweep: return nextSweep (a);
        case kImpulses:
        {
            double v = 0.0;
            if (impulseAcc >= 1.0)
            {
                v = a;
                impulseAcc -= 1.0;
            }
            impulseAcc += blockRate / fs;
            return v;
        }
        default: break;
    }
    return 0.0;
}

// ------------------------------------------------------------------------------------------ process
void SoundGeneratorProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2 || fs <= 0.0)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    const std::uint32_t seed = noiseSeed.load();
    if (seed != seedUsed)
    {
        seedUsed = seed;
        reseedNoise();
    }

    const Params p = readParams();
    blockSweepStart = p.sweepStart;
    blockSweepEnd = p.sweepEnd;
    blockSweepTime = p.sweepTime;
    blockRate = p.rate;
    blockLoop = p.loop;
    targetSignal = p.signal;

    // ---- control: start, restart, targets
    const bool idle = genG.cur == 0.0 && genG.tgt == 0.0;
    if (p.on && ! wasOn)
    {
        if (idle)
        {
            curSignal = p.signal;
            resetSignal (p);
            swG.setCurrent (1.0);
            fading = false;
            restartRequested = false;
        }
        else
            restartRequested = true;
    }
    else if (p.on && ! idle && ! fading && p.signal != curSignal)
        restartRequested = true;
    wasOn = p.on;

    if (restartRequested && ! fading)
    {
        swG.setTarget (0.0, fadeSamples);
        fading = true;
        restartRequested = false;
    }

    genG.setTarget (p.on ? 1.0 : 0.0, rampSamples);
    inG.setTarget (p.on && ! p.addInput ? 0.0 : 1.0, rampSamples);
    amp.setTarget (dsp::dbToGain (p.level), rampSamples);
    f1r.setTarget (p.f1, rampSamples);
    f2r.setTarget (p.f2, rampSamples);
    // channel gains: mono always gives both sides; a generator that is off starts from the right gains at once
    const double wantL = p.mono || p.channels != kRight ? 1.0 : 0.0;
    const double wantR = p.mono ? 1.0 : (p.channels == kLeft ? 0.0 : (p.channels == kOpposite ? -1.0 : 1.0));
    if (p.mono || idle)
    {
        chL.setCurrent (wantL);
        chR.setCurrent (wantR);
    }
    else
    {
        chL.setTarget (wantL, rampSamples);
        chR.setTarget (wantR, rampSamples);
    }

    float peakIn[2] = { 0.0f, 0.0f }, peakOut[2] = { 0.0f, 0.0f };
    const bool quiet = genG.cur == 0.0 && genG.tgt == 0.0 && inG.cur == 1.0 && inG.tgt == 1.0;

    if (quiet)
    {
        // generator off: the input passes untouched (NaN / Inf and huge values are cleaned)
        amp.setCurrent (dsp::dbToGain (p.level));
        f1r.setCurrent (p.f1);
        f2r.setCurrent (p.f2);
        for (int i = 0; i < n; ++i)
        {
            if (p.mono)
            {
                const float m = (float) (0.5 * (sanitiseInput (left[i]) + sanitiseInput (right[i])));
                left[i] = right[i] = m;
            }
            else
            {
                if (! (std::abs (left[i]) <= (float) kOutputLimit))
                    left[i] = (float) sanitiseInput (left[i]);
                if (! (std::abs (right[i]) <= (float) kOutputLimit))
                    right[i] = (float) sanitiseInput (right[i]);
            }
            peakIn[0] = std::max (peakIn[0], std::abs (left[i]));
            peakIn[1] = std::max (peakIn[1], std::abs (right[i]));
        }
        peakOut[0] = peakIn[0];
        peakOut[1] = peakIn[1];
    }
    else
    {
        bool bad = false;
        for (int i = 0; i < n; ++i)
        {
            double xl = sanitiseInput (left[i]), xr = sanitiseInput (right[i]);
            if (p.mono)
                xl = xr = 0.5 * (xl + xr);
            peakIn[0] = std::max (peakIn[0], (float) std::abs (xl));
            peakIn[1] = std::max (peakIn[1], (float) std::abs (xr));

            const double gain = genG.next();
            const double keep = inG.next();
            const double gl = chL.next(), gr = chR.next();
            const double sw = swG.next();
            if (fading && sw == 0.0 && ! swG.active())
            {
                curSignal = targetSignal;
                resetSignal (p);
                fading = false;
                swG.setTarget (1.0, fadeSamples);
            }

            double g = nextGenerated (amp.next()) * sw;
            if (! (std::abs (g) <= 64.0))
            {
                bad = true;
                g = 0.0;
            }
            g *= gain;
            const double yl = clampOutput (xl * keep + g * gl);
            const double yr = clampOutput (xr * keep + g * gr);
            left[i] = (float) yl;
            right[i] = (float) yr;
            peakOut[0] = std::max (peakOut[0], (float) std::abs (yl));
            peakOut[1] = std::max (peakOut[1], (float) std::abs (yr));
        }
        if (bad || ! stateIsFinite())
            resetAllState();
    }

    meters.holdMax (kMeterInL, (float) dsp::gainToDb ((double) peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb ((double) peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb ((double) peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb ((double) peakOut[1]));
}
} // namespace ofx::soundgenerator
