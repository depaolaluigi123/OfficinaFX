#include "AutoLevelProcessor.h"

#include "AutoLevelEditor.h"
#include "AutoLevelIds.h"
#include "AutoLevelPresets.h"
#include "AutoLevelStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::autolevel
{
using namespace core;

enum P { pTarget, pMin, pMax, pSpeed, pSens, pMusic, pMode, pWrite, pOut };

juce::AudioProcessor::BusesProperties AutoLevelProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout AutoLevelProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::target, "Target", linearRange (-40.f, 0.f, 0.1f), -20.f, "dB", 1));
    l.add (makeFloat (ids::rangeMin, "Max Cut", linearRange (-24.f, 0.f, 0.1f), -12.f, "dB", 1));
    l.add (makeFloat (ids::rangeMax, "Max Boost", linearRange (0.f, 24.f, 0.1f), 12.f, "dB", 1));
    l.add (makeChoice (ids::speed, "Speed", { "Slow", "Medium", "Fast" }, kMedium));
    l.add (makeFloat (ids::sensitivity, "Sensitivity", linearRange (0.f, 100.f, 0.1f), 20.f, "%", 0));
    l.add (makeFloat (ids::musicSensitivity, "Music sensitivity", linearRange (0.f, 100.f, 0.1f), 0.f, "%", 0));
    l.add (makeChoice (ids::mode, "Mode", { "Vocal", "Bass" }, kVocal));
    l.add (makeFloat (ids::controlGain, "Control gain", linearRange (-24.f, 24.f, 0.01f), 0.f, "dB", 1));
    l.add (makeBool (ids::write, "Write", false));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.f, 12.f, 0.1f), 0.f, "dB", 1));
    return l;
}

AutoLevelProcessor::AutoLevelProcessor()
    : OfxProcessor (makeBuses(), "AutoLevel", createLayout()), presets (apvts, "AutoLevel", makeFactoryPresets())
{
    registerStrings();
    const char* names[] = { ids::target, ids::rangeMin, ids::rangeMax, ids::speed, ids::sensitivity,
                            ids::musicSensitivity, ids::mode, ids::write, ids::outGain };
    for (int i = 0; i < 9; ++i)
        p[i] = apvts.getRawParameterValue (names[i]);
    controlParam = apvts.getParameter (ids::controlGain);
    startTimerHz (30);
}

AutoLevelProcessor::~AutoLevelProcessor()
{
    stopTimer();
    if (gestureOpen && controlParam != nullptr)
        controlParam->endChangeGesture();
}

void AutoLevelProcessor::flushHostWrites()
{
    if (controlParam == nullptr)
        return;
    if (pendingDirty.exchange (false))
    {
        if (! gestureOpen)
        {
            controlParam->beginChangeGesture();
            gestureOpen = true;
        }
        controlParam->setValueNotifyingHost (controlParam->convertTo0to1 (pendingWrite.load()));
        idleTicks = 0;
    }
    else if (gestureOpen && ++idleTicks >= 6)
    {
        controlParam->endChangeGesture();
        gestureOpen = false;
    }
}

juce::AudioProcessorEditor* AutoLevelProcessor::createEditor() { return new AutoLevelEditor (*this); }

void AutoLevelProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    pwA = pwB = pwMusic = pwIdle = 0.0;
    gDb = 0.0;
    currentGain.store (0.0f);
    lowpass.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, 150.0, 0.7071));
    lowpass.reset();
}

void AutoLevelProcessor::onHostReset() noexcept
{
    pwA = pwB = pwMusic = pwIdle = 0.0;
    gDb = 0.0;
    currentGain.store (0.0f);
    lowpass.reset();
}

void AutoLevelProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn();
    const bool useSc = isSidechainActive() && buffer.getNumChannels() >= 4;

    const double target = p[pTarget]->load();
    const double rMin = p[pMin]->load(), rMax = juce::jmax ((double) p[pMin]->load(), (double) p[pMax]->load());
    const int speed = (int) p[pSpeed]->load();
    const double idleThr = -70.0 + 0.5 * p[pSens]->load();
    const double musicAmt = p[pMusic]->load() * 0.01;
    const bool bass = (int) p[pMode]->load() == kBass;
    const bool write = p[pWrite]->load() > 0.5f;
    const double outLin = dsp::dbToGain (p[pOut]->load());

    const auto coef = [this] (double ms) { return 1.0 - std::exp (-1.0 / (ms * 0.001 * fs)); };
    const double cA = coef (100.0), cIdle = coef (10.0), cB = coef (500.0), cM = coef (400.0);
    const double cGain = coef (speed == kSlow ? 1500.0 : speed == kMedium ? 600.0 : 200.0);

    float peak[2] = { 0.f, 0.f };
    float* ch[2] = { buffer.getWritePointer (0), nch > 1 ? buffer.getWritePointer (1) : nullptr };
    const float* sc0 = useSc ? buffer.getReadPointer (2) : nullptr;
    const float* sc1 = useSc ? buffer.getReadPointer (3) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        double x[2] = { 0.0, 0.0 };
        for (int c = 0; c < nch; ++c)
            x[c] = std::isfinite (ch[c][i]) ? (double) ch[c][i] : 0.0;
        if (nch == 2 && mono)
            x[0] = x[1] = 0.5 * (x[0] + x[1]);
        if (nch == 1)
            x[1] = x[0];

        double det = 0.5 * (x[0] + x[1]);
        if (bass)
            det = lowpass.process (det);
        const double sq = det * det;
        pwA += (sq - pwA) * cA;
        pwB += (sq - pwB) * cB;
        pwIdle += (sq - pwIdle) * cIdle;
        pwIdle = dsp::flushTiny (pwIdle);
        pwA = dsp::flushTiny (pwA);
        pwB = dsp::flushTiny (pwB);
        // bass mode: reject short spills by never letting the fast level exceed the slow one by more than 6 dB
        const double pw = bass ? juce::jmin (pwA, 4.0 * pwB) : pwA;
        const double levelDb = dsp::powerToDb (pw);

        double tgt = target;
        if (useSc)
        {
            const double s = 0.5 * ((double) sc0[i] + (double) sc1[i]);
            pwMusic += ((std::isfinite (s) ? s * s : 0.0) - pwMusic) * cM;
            pwMusic = dsp::flushTiny (pwMusic);
            tgt += musicAmt * juce::jlimit (0.0, 12.0, dsp::powerToDb (pwMusic) - target);
        }

        if (dsp::powerToDb (pwIdle) > idleThr) // fast detector decides idle so the hold starts right when the signal stops
        {
            const double desired = juce::jlimit (rMin, rMax, tgt - levelDb);
            gDb += (desired - gDb) * cGain;
        }
        gDb = juce::jlimit (rMin, rMax, gDb);

        const double g = dsp::dbToGain (gDb) * outLin;
        for (int c = 0; c < nch; ++c)
        {
            const double y = juce::jlimit (-16.0, 16.0, x[c] * g);
            ch[c][i] = (float) y;
            peak[c] = juce::jmax (peak[c], (float) std::abs (y));
        }
    }
    currentGain.store ((float) gDb);
    // Published on every block while the transport runs, even when the gain is steady: the gesture must stay
    // open, otherwise a host in touch mode falls back to the old envelope value.
    bool playing = true;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            playing = position->getIsPlaying();
    if (write && playing && controlParam != nullptr)
    {
        pendingWrite.store ((float) gDb); // published here, written to the host from the message-thread timer
        pendingDirty.store (true);
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::autolevel
