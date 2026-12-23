#include "TunerProcessor.h"

#include "TunerEditor.h"
#include "TunerIds.h"
#include "TunerPresets.h"
#include "TunerStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::tuner
{
using namespace core;

namespace
{
    constexpr double kMuteFadeSeconds = 0.010;
    constexpr double kHoldSeconds = 1.0;
    constexpr double kSmoothSeconds = 0.060;
    constexpr double kJumpCents = 60.0;
    constexpr double kForgetSeconds = 0.3; // a gap longer than this between voiced results starts a new note
    constexpr double kEnergySeconds = 0.05;
    constexpr double kOutLimit = 32.0;
    constexpr std::uint32_t kStaleMs = 2500; // the audio thread has not run for this long (bypass, stopped host)

    double median5 (const double* v, int n) noexcept
    {
        double a[5];
        for (int i = 0; i < n; ++i)
            a[i] = v[i];
        std::sort (a, a + n);
        return n % 2 == 1 ? a[n / 2] : 0.5 * (a[n / 2 - 1] + a[n / 2]);
    }
} // namespace

juce::AudioProcessor::BusesProperties TunerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout TunerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::reference, "Reference", linearRange (430.0f, 450.0f, 0.1f), 440.0f, "Hz", 1));
    l.add (makeChoice (ids::tuning, "Tuning", { "Chromatic", "Guitar", "Guitar Drop D", "Bass 4", "Bass 5", "Ukulele" }, kChromatic));
    l.add (makeFloat (ids::transpose, "Transpose", linearRange (-6.0f, 6.0f, 1.0f), 0.0f, "st", 0));
    l.add (makeBool (ids::mute, "Mute", false));
    return l;
}

TunerProcessor::TunerProcessor()
    : OfxProcessor (makeBuses(), "Tuner", createLayout()),
      presets (apvts, "Tuner", makeFactoryPresets())
{
    registerStrings();
    pReference = apvts.getRawParameterValue (ids::reference);
    pTuning = apvts.getRawParameterValue (ids::tuning);
    pTranspose = apvts.getRawParameterValue (ids::transpose);
    pMute = apvts.getRawParameterValue (ids::mute);
    setLatencySamples (0);
}

TunerProcessor::~TunerProcessor() = default;

juce::AudioProcessorEditor* TunerProcessor::createEditor()
{
    return new TunerEditor (*this);
}

void TunerProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    detector.prepare (fs, {});
    energyCoef = 1.0 - std::exp (-1.0 / (kEnergySeconds * fs));
    muteStep = 1.0 / (kMuteFadeSeconds * fs);
    smoothCoef = 1.0 - std::exp (-detector.getHopSeconds() / kSmoothSeconds);
    holdSamples = (std::int64_t) (kHoldSeconds * fs);
    eL = eR = eMid = 0.0;
    useLouder = false;
    muteGain = pMute->load() > 0.5f ? 0.0 : 1.0;
    clock = lastVoiced = 0;
    clearHistory();
    active = false;
    publish (false);
    stamp.store (juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    setLatencySamples (0);
}

void TunerProcessor::clearHistory() noexcept
{
    historyCount = 0;
    historyPos = 0;
    hasSmoothed = false;
}

void TunerProcessor::publish (bool isActive) noexcept
{
    int note = 0, str = -1;
    double cents = 0.0, hz = 0.0;
    if (isActive)
    {
        const double ref = (double) pReference->load();
        const double midi = hzToMidi (std::exp2 (smoothed), ref);
        const Target t = pickTarget (midi, juce::roundToInt (pTuning->load()), juce::roundToInt (pTranspose->load()));
        note = t.midiNote;
        str = t.stringIndex;
        cents = t.cents;
        hz = std::exp2 (smoothed);
    }
    const unsigned s = seq.load (std::memory_order_relaxed);
    seq.store (s + 1, std::memory_order_release);
    rActive.store (isActive, std::memory_order_relaxed);
    rNote.store (note, std::memory_order_relaxed);
    rString.store (str, std::memory_order_relaxed);
    rCents.store (cents, std::memory_order_relaxed);
    rHz.store (hz, std::memory_order_relaxed);
    seq.store (s + 2, std::memory_order_release);
}

TunerProcessor::Reading TunerProcessor::getReading() const noexcept
{
    Reading r;
    for (int tries = 0; tries < 16; ++tries)
    {
        const unsigned s1 = seq.load (std::memory_order_acquire);
        if (s1 & 1u)
            continue;
        r.active = rActive.load (std::memory_order_relaxed);
        r.midiNote = rNote.load (std::memory_order_relaxed);
        r.stringIndex = rString.load (std::memory_order_relaxed);
        r.cents = rCents.load (std::memory_order_relaxed);
        r.hz = rHz.load (std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_acquire);
        if (seq.load (std::memory_order_relaxed) == s1)
            break;
    }
    if (r.active && juce::Time::getMillisecondCounter() - stamp.load (std::memory_order_relaxed) > kStaleMs)
        r = Reading {};
    return r;
}

void TunerProcessor::onResult() noexcept
{
    const auto& res = detector.get();
    if (! res.voiced || ! (res.hz > 0.0))
        return;

    if (hasSmoothed && clock - lastVoiced > (std::int64_t) (kForgetSeconds * fs))
        clearHistory();
    lastVoiced = clock;

    history[historyPos] = std::log2 (res.hz);
    historyPos = (historyPos + 1) % 5;
    historyCount = std::min (historyCount + 1, 5);
    const double med = median5 (history, historyCount);

    if (! hasSmoothed || std::abs (med - smoothed) * 1200.0 > kJumpCents)
        smoothed = med;
    else
        smoothed += smoothCoef * (med - smoothed);
    hasSmoothed = true;
    active = true;
    publish (true);
}

void TunerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);
    const bool mono = isMonoOn();
    const double muteTarget = pMute->load() > 0.5f ? 0.0 : 1.0;
    peakIn[0] = peakIn[1] = peakOut[0] = peakOut[1] = 0.0;

    for (int i = 0; i < n; ++i)
    {
        const double l = std::isfinite (left[i]) ? (double) left[i] : 0.0;
        const double r = std::isfinite (right[i]) ? (double) right[i] : 0.0;
        peakIn[0] = std::max (peakIn[0], std::abs (l));
        peakIn[1] = std::max (peakIn[1], std::abs (r));

        // detector input: (L+R)/2, or the louder channel when the two (nearly) cancel
        const double mid = 0.5 * (l + r);
        eL += energyCoef * (l * l - eL);
        eR += energyCoef * (r * r - eR);
        eMid += energyCoef * (mid * mid - eMid);
        const double loud = std::max (eL, eR);
        if (! useLouder && eMid < 0.1 * loud)
            useLouder = true;
        else if (useLouder && eMid > 0.2 * loud)
            useLouder = false;
        if (detector.push (useLouder ? (eL >= eR ? l : r) : mid))
            onResult();

        if (active && clock - lastVoiced > holdSamples)
        {
            active = false;
            clearHistory();
            publish (false);
        }
        ++clock;

        // output: untouched, unless mono or mute
        double ol = l, orr = r;
        if (mono)
            ol = orr = mid;
        if (muteGain != muteTarget)
        {
            muteGain = muteGain < muteTarget ? std::min (muteTarget, muteGain + muteStep)
                                             : std::max (muteTarget, muteGain - muteStep);
        }
        if (muteGain != 1.0)
        {
            ol *= muteGain;
            orr *= muteGain;
        }
        ol = std::clamp (ol, -kOutLimit, kOutLimit);
        orr = std::clamp (orr, -kOutLimit, kOutLimit);
        left[i] = (float) ol;
        right[i] = (float) orr;
        peakOut[0] = std::max (peakOut[0], std::abs (ol));
        peakOut[1] = std::max (peakOut[1], std::abs (orr));
    }

    stamp.store (juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    if (active)
        publish (true); // follows changes of reference, tuning and transposition between two results
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
}
} // namespace ofx::tuner
