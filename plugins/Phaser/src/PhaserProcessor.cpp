#include "PhaserProcessor.h"

#include "PhaserEditor.h"
#include "PhaserIds.h"
#include "PhaserPresets.h"
#include "PhaserStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::phaser
{
using namespace core;

juce::AudioProcessor::BusesProperties PhaserProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhaserProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto hz = [] (float v, int) { return formatFrequency (v); };

    layout.add (makeFloat (i::notches, "Notch Count", linearRange (2.0f, 24.0f, 1.0f), 6.0f, {}, 0, util::unitText (0, "")));
    layout.add (makeFloat (i::minFreq, "Sweep Low", logRange (20.0f, 10000.0f), 200.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::maxFreq, "Sweep High", logRange (100.0f, 20000.0f), 4000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::rate, "Rate", logRange (0.01f, 20.0f), 0.4f, {}, 2, util::unitText (2, "Hz")));
    layout.add (makeChoice (i::sync, "Sync", util::syncChoices(), 0));
    layout.add (makeChoice (i::waveform, "Waveform",
                            { "Sine", "Triangle", "Saw up", "Saw down", "Square", "Smooth random" }, kSine));
    layout.add (makeFloat (i::depth, "Depth", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::feedback, "Feedback", linearRange (-99.0f, 99.0f, 0.1f), 30.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeBool (i::invFeedback, "Invert Feedback", false));
    layout.add (makeFloat (i::fbDelay, "Feedback Delay", linearRange (0.0f, 50.0f, 0.1f), 0.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeFloat (i::fbDecay, "Feedback Decay", linearRange (0.0f, 100.0f, 0.1f), 0.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeFloat (i::fbDensity, "Feedback Diffusion", linearRange (0.0f, 100.0f, 0.1f), 0.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeFloat (i::fbLowCut, "Feedback Low Cut", logRange (20.0f, 2000.0f), 20.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::fbHighCut, "Feedback High Cut", logRange (1000.0f, 20000.0f), 20000.0f, {}, 0, hz,
                           parseFrequency));
    layout.add (makeFloat (i::stereo, "Stereo", linearRange (0.0f, 180.0f, 1.0f), 90.0f, {}, 0, util::unitText (0, "deg")));
    layout.add (makeFloat (i::preDelay, "Pre-delay", linearRange (0.0f, 50.0f, 0.1f), 0.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeChoice (i::wetMode, "Output Mode", { "Mix", "Wet only" }, kMixMode));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 50.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::gain, "Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::unitText (1, "dB")));
    layout.add (makeBool (i::pause, "Pause", false));
    // Declared as the notch network, so that a session or user preset saved without it keeps its sound; the
    // constructor selects the stages for a new instance.
    layout.add (makeChoice (i::structure, "Structure", { "Stages", "Notches" }, kByNotches));
    layout.add (makeChoice (i::stages, "Stages", { "2", "4", "6", "8" }, 1));
    return layout;
}

PhaserProcessor::PhaserProcessor()
    : OfxProcessor (makeBuses(), "Phaser", createLayout()),
      presets (apvts, "Phaser", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    notchesP = get (i::notches);
    minP = get (i::minFreq);
    maxP = get (i::maxFreq);
    rateP = get (i::rate);
    syncP = get (i::sync);
    waveP = get (i::waveform);
    depthP = get (i::depth);
    fbP = get (i::feedback);
    invP = get (i::invFeedback);
    fbDelayP = get (i::fbDelay);
    fbDecayP = get (i::fbDecay);
    fbDensityP = get (i::fbDensity);
    lowCutP = get (i::fbLowCut);
    highCutP = get (i::fbHighCut);
    stereoP = get (i::stereo);
    preP = get (i::preDelay);
    wetModeP = get (i::wetMode);
    mixP = get (i::mix);
    gainP = get (i::gain);
    pauseP = get (i::pause);
    monoP = get (i::mono);
    structureP = get (i::structure);
    stagesP = get (i::stages);
    apvts.getParameter (i::structure)->setValueNotifyingHost (0.0f);
}

juce::AudioProcessorEditor* PhaserProcessor::createEditor()
{
    return new PhaserEditor (*this);
}

void PhaserProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void PhaserProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params PhaserProcessor::readParams() const noexcept
{
    Params p;
    p.classic = (int) std::lround (structureP->load()) == kByStages;
    p.stages = 2 + 2 * std::clamp ((int) std::lround (stagesP->load()), 0, 3);
    p.notches = std::clamp ((int) std::lround (notchesP->load()), 2, Engine::kMaxNotches);
    p.minFreq = minP->load();
    p.maxFreq = std::max ((double) maxP->load(), p.minFreq * 1.5); // the range is never empty
    p.rate = rateP->load();
    p.sync = (int) syncP->load();
    p.waveform = (int) waveP->load();
    p.depth = depthP->load() * 0.01;
    p.feedback = fbP->load() * 0.01 * (invP->load() > 0.5f ? -1.0 : 1.0);
    p.fbDelayMs = fbDelayP->load();
    p.fbDecay = fbDecayP->load() * 0.01;
    p.fbDensity = fbDensityP->load() * 0.01;
    p.fbLowCut = lowCutP->load();
    p.fbHighCut = highCutP->load();
    p.stereoDegrees = stereoP->load();
    p.preDelayMs = preP->load();
    p.wetMode = (int) wetModeP->load();
    p.mix = mixP->load() * 0.01;
    p.gain = dsp::dbToGain (gainP->load());
    p.pause = pauseP->load() > 0.5f;
    p.mono = monoP->load() > 0.5f;
    return p;
}

void PhaserProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const Params p = readParams();
    const auto tempo = dsp::readHostTempo (getPlayHead());
    BlockMeters m;
    engine.process (p, tempo, buffer.getWritePointer (0), buffer.getWritePointer (1), n, m);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
}
} // namespace ofx::phaser
