#include "MultibandCompressorProcessor.h"

#include "MultibandCompressorEditor.h"
#include "MultibandCompressorIds.h"
#include "MultibandCompressorPresets.h"
#include "MultibandCompressorStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::multibandcompressor
{
using namespace core;

juce::AudioProcessor::BusesProperties MultibandCompressorProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
}

juce::AudioProcessorValueTreeState::ParameterLayout MultibandCompressorProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto freq = [] (float v, int) { return formatFrequency (v); };
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto ratioText = [] (float v, int) { return juce::String (v, v < 10.0f ? 2 : 1) + ":1"; };

    layout.add (makeFloat (i::bands, "Bands", linearRange (2.0f, 6.0f, 1.0f), 4.0f, {}, 0));
    layout.add (makeChoice (i::xoverMode, "Crossover Mode", { "Minimum phase", "Linear phase" }, kMinimumPhase));
    const float xoverDefaults[5] = { 120.0f, 600.0f, 2500.0f, 7000.0f, 14000.0f };
    for (int k = 0; k < 5; ++k)
        layout.add (makeFloat (i::xover[k], ("Crossover " + juce::String (k + 1)).toRawUTF8(),
                               logRange (20.0f, 20000.0f), xoverDefaults[k], {}, 0, freq, parseFrequency));
    layout.add (makeFloat (i::knee, "Knee", linearRange (0.0f, 24.0f, 0.1f), 6.0f, "dB", 1));
    layout.add (makeChoice (i::releaseMode, "Release Mode", { "Manual", "Auto" }, kManual));
    layout.add (makeChoice (i::character, "Character", { "Clean", "Smooth" }, kClean));
    layout.add (makeChoice (i::scSource, "SC Source", { "Internal", "External" }, kInternal));
    layout.add (makeFloat (i::lookahead, "Lookahead", linearRange (0.0f, 10.0f, 0.1f), 0.0f, {}, 1,
                           [] (float v, int) { return juce::String (v, 1) + " ms"; }, parseMilliseconds));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));

    for (int k = 0; k < kMaxBands; ++k)
    {
        const juce::String n (k + 1);
        auto nm = [&n] (const char* what) { return "Band " + n + " " + what; };
        layout.add (makeFloat (i::thr[k], nm ("Threshold").toRawUTF8(), linearRange (-80.0f, 0.0f, 0.1f), -20.0f, "dB", 1));
        layout.add (makeFloat (i::range[k], nm ("Range").toRawUTF8(), linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
        layout.add (makeFloat (i::ratio[k], nm ("Ratio").toRawUTF8(), logRange (1.0f, 20.0f), 3.0f, {}, 2, ratioText));
        layout.add (makeFloat (i::attack[k], nm ("Attack").toRawUTF8(), logRange (0.1f, 500.0f), 10.0f, {}, 2, ms, parseMilliseconds));
        layout.add (makeFloat (i::release[k], nm ("Release").toRawUTF8(), logRange (5.0f, 5000.0f), 150.0f, {}, 1, ms, parseMilliseconds));
        layout.add (makeFloat (i::gain[k], nm ("Gain").toRawUTF8(), linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
        layout.add (makeBool (i::solo[k], nm ("Solo").toRawUTF8(), false));
        layout.add (makeBool (i::bypass[k], nm ("Bypass").toRawUTF8(), false));
        layout.add (makeBool (i::mute[k], nm ("Mute").toRawUTF8(), false));
        layout.add (makeChoice (i::sc[k], nm ("Detector").toRawUTF8(), { "Wide", "Band" }, kScBand));
    }

    for (int d = 0; d < kNumDyn; ++d)
    {
        const juce::String n (d + 1);
        auto nm = [&n] (const char* what) { return "Dynamic " + n + " " + what; };
        layout.add (makeBool (i::dynOn[d], nm ("On").toRawUTF8(), false));
        layout.add (makeFloat (i::dynFreq[d], nm ("Frequency").toRawUTF8(), logRange (20.0f, 20000.0f), d == 0 ? 1000.0f : 4000.0f,
                               {}, 0, freq, parseFrequency));
        layout.add (makeFloat (i::dynQ[d], nm ("Q").toRawUTF8(), logRange (0.3f, 10.0f), 1.0f, {}, 2));
        layout.add (makeFloat (i::dynThr[d], nm ("Threshold").toRawUTF8(), linearRange (-80.0f, 0.0f, 0.1f), -20.0f, "dB", 1));
        layout.add (makeFloat (i::dynRange[d], nm ("Range").toRawUTF8(), linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
        layout.add (makeFloat (i::dynAttack[d], nm ("Attack").toRawUTF8(), logRange (0.1f, 500.0f), 10.0f, {}, 2, ms, parseMilliseconds));
        layout.add (makeFloat (i::dynRelease[d], nm ("Release").toRawUTF8(), logRange (5.0f, 5000.0f), 150.0f, {}, 1, ms, parseMilliseconds));
        layout.add (makeFloat (i::dynGain[d], nm ("Gain").toRawUTF8(), linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
        layout.add (makeBool (i::dynSolo[d], nm ("Solo").toRawUTF8(), false));
    }
    return layout;
}

MultibandCompressorProcessor::MultibandCompressorProcessor()
    : OfxProcessor (makeBuses(), "MultibandCompressor", createLayout()),
      presets (apvts, "MultibandCompressor", makeFactoryPresets())
{
    registerStrings();
    namespace i = ids;
    pBands = get (i::bands);
    pXoverMode = get (i::xoverMode);
    for (int k = 0; k < 5; ++k)
        pXover[k] = get (i::xover[k]);
    pKnee = get (i::knee);
    pReleaseMode = get (i::releaseMode);
    pCharacter = get (i::character);
    pScSource = get (i::scSource);
    pLookahead = get (i::lookahead);
    pOutGain = get (i::outGain);
    pMix = get (i::mix);
    pMono = get (suite_ids::mono);
    for (int k = 0; k < kMaxBands; ++k)
        bandRaw[k] = { get (i::thr[k]), get (i::range[k]), get (i::ratio[k]), get (i::attack[k]), get (i::release[k]),
                       get (i::gain[k]), get (i::solo[k]), get (i::bypass[k]), get (i::mute[k]), get (i::sc[k]) };
    for (int d = 0; d < kNumDyn; ++d)
        dynRaw[d] = { get (i::dynOn[d]), get (i::dynFreq[d]), get (i::dynQ[d]), get (i::dynThr[d]), get (i::dynRange[d]),
                      get (i::dynAttack[d]), get (i::dynRelease[d]), get (i::dynGain[d]), get (i::dynSolo[d]) };

    apvts.addParameterListener (ids::xoverMode, this);
    apvts.addParameterListener (ids::lookahead, this);
}

MultibandCompressorProcessor::~MultibandCompressorProcessor()
{
    apvts.removeParameterListener (ids::xoverMode, this);
    apvts.removeParameterListener (ids::lookahead, this);
}

juce::AudioProcessorEditor* MultibandCompressorProcessor::createEditor()
{
    return new MultibandCompressorEditor (*this);
}

int MultibandCompressorProcessor::computeLatency() const noexcept
{
    const int xo = (int) pXoverMode->load() == kLinearPhase ? Engine::linearLatency (currentSampleRate) : 0;
    return xo + Engine::lookaheadSamples (pLookahead->load(), currentSampleRate);
}

void MultibandCompressorProcessor::parameterChanged (const juce::String&, float)
{
    setLatencySamples (computeLatency());
}

void MultibandCompressorProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate, maxBlockSize);
    setLatencySamples (computeLatency());
}

void MultibandCompressorProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params MultibandCompressorProcessor::readParams() const noexcept
{
    Params p;
    p.bands = juce::roundToInt (pBands->load());
    p.xoverMode = (int) pXoverMode->load();
    for (int k = 0; k < 5; ++k)
        p.xover[k] = pXover[k]->load();
    p.knee = pKnee->load();
    p.releaseMode = (int) pReleaseMode->load();
    p.character = (int) pCharacter->load();
    p.scSource = (int) pScSource->load();
    p.lookahead = pLookahead->load();
    p.outGain = pOutGain->load();
    p.mix = pMix->load();
    p.mono = pMono->load() > 0.5f;
    for (int k = 0; k < kMaxBands; ++k)
    {
        const auto& r = bandRaw[k];
        auto& b = p.band[k];
        b.thr = r.thr->load();
        b.range = r.range->load();
        b.ratio = r.ratio->load();
        b.attack = r.attack->load();
        b.release = r.release->load();
        b.gain = r.gain->load();
        b.solo = r.solo->load() > 0.5f;
        b.bypass = r.bypass->load() > 0.5f;
        b.mute = r.mute->load() > 0.5f;
        b.sc = (int) r.sc->load();
    }
    for (int d = 0; d < kNumDyn; ++d)
    {
        const auto& r = dynRaw[d];
        auto& b = p.dyn[d];
        b.on = r.on->load() > 0.5f;
        b.freq = r.freq->load();
        b.q = r.q->load();
        b.thr = r.thr->load();
        b.range = r.range->load();
        b.attack = r.attack->load();
        b.release = r.release->load();
        b.gain = r.gain->load();
        b.solo = r.solo->load() > 0.5f;
    }
    return p;
}

void MultibandCompressorProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const Params p = readParams();
    const float *scL = nullptr, *scR = nullptr;
    if (isSidechainActive() && buffer.getNumChannels() >= 4)
    {
        scL = buffer.getReadPointer (2);
        scR = buffer.getReadPointer (3);
    }
    BlockMeters m;
    engine.process (p, buffer.getWritePointer (0), buffer.getWritePointer (1), scL, scR, n, m);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
    for (int b = 0; b < kMaxBands; ++b)
        meters.holdMax (kMeterBand0 + b, (float) m.bandGainDb[b]);
    for (int d = 0; d < kNumDyn; ++d)
        meters.holdMax (kMeterDyn0 + d, (float) m.dynGainDb[d]);
}
} // namespace ofx::multibandcompressor
