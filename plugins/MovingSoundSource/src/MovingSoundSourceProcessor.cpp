#include "MovingSoundSourceProcessor.h"

#include "MovingSoundSourceEditor.h"
#include "MovingSoundSourceIds.h"
#include "MovingSoundSourcePresets.h"
#include "MovingSoundSourceStrings.h"

namespace ofx::movingsoundsource
{
using namespace core;

juce::AudioProcessor::BusesProperties MovingSoundSourceProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout MovingSoundSourceProcessor::createLayout()
{
    namespace i = ids;
    using util::unitText;
    APVTS::ParameterLayout layout;
    const auto pct = [] (const char* id, const char* name, float def)
    { return makeFloat (id, name, linearRange (0.0f, 100.0f, 0.1f), def, {}, 0, unitText (0, "%")); };
    const auto pos = [] (const char* id, const char* name, float def)
    { return makeFloat (id, name, linearRange (-1.0f, 1.0f, 0.01f), def, {}, 2, unitText (2, "")); };

    layout.add (pos (i::startX, "From X", -1.0f));
    layout.add (pos (i::startY, "From Y", 0.3f));
    layout.add (pos (i::endX, "To X", 1.0f));
    layout.add (pos (i::endY, "To Y", 0.3f));
    layout.add (makeFloat (i::bend, "Path Curve", linearRange (-1.0f, 1.0f, 0.01f), 0.0f, {}, 2, unitText (2, "")));
    layout.add (makeFloat (i::trackTime, "Pass Duration", logRange (0.1f, 20.0f), 2.0f, {}, 2, unitText (2, "s")));
    layout.add (makeChoice (i::sync, "Sync", util::syncChoices(), 0));
    layout.add (pct (i::centerTime, "Closest Point", 50.0f));
    layout.add (makeChoice (i::direction, "Direction", { "Forward", "Reverse", "Ping-pong" }, kForward));
    layout.add (makeChoice (i::trigger, "Trigger", { "Manual", "Host play", "Input level" }, kManual));
    layout.add (makeBool (i::manualPad, "Start Pass", false));
    layout.add (makeFloat (i::trigThreshold, "Trigger Threshold", linearRange (-60.0f, 0.0f, 0.1f), -30.0f, {}, 1,
                           unitText (1, "dB")));
    layout.add (makeFloat (i::scale, "Scale", logRange (1.0f, 300.0f), 30.0f, {}, 1, unitText (1, "m")));
    layout.add (pct (i::gainAmt, "Gain Amount", 100.0f));
    layout.add (pct (i::panAmt, "Pan Amount", 100.0f));
    layout.add (pct (i::pitchAmt, "Pitch Amount", 100.0f));
    layout.add (pct (i::airDampAmt, "Air Damp Amount", 50.0f));
    layout.add (pct (i::reverbAmt, "Reverb Amount", 30.0f));
    layout.add (makeFloat (i::reverbTime, "Reverb Time", logRange (0.1f, 5.0f), 0.8f, {}, 2, unitText (2, "s")));
    layout.add (pct (i::reverbBright, "Reverb Brightness", 50.0f));
    layout.add (makeFloat (i::outGain, "Output Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, unitText (1, "dB")));
    return layout;
}

MovingSoundSourceProcessor::MovingSoundSourceProcessor()
    : OfxProcessor (makeBuses(), "MovingSoundSource", createLayout()),
      presets (apvts, "MovingSoundSource", makeFactoryPresets())
{
    registerStrings();
    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    startXP = get (i::startX);
    startYP = get (i::startY);
    endXP = get (i::endX);
    endYP = get (i::endY);
    bendP = get (i::bend);
    trackTimeP = get (i::trackTime);
    syncP = get (i::sync);
    centerP = get (i::centerTime);
    directionP = get (i::direction);
    triggerP = get (i::trigger);
    padP = get (i::manualPad);
    thresholdP = get (i::trigThreshold);
    scaleP = get (i::scale);
    gainAmtP = get (i::gainAmt);
    panAmtP = get (i::panAmt);
    pitchAmtP = get (i::pitchAmt);
    airP = get (i::airDampAmt);
    reverbAmtP = get (i::reverbAmt);
    reverbTimeP = get (i::reverbTime);
    reverbBrightP = get (i::reverbBright);
    outGainP = get (i::outGain);
}

juce::AudioProcessorEditor* MovingSoundSourceProcessor::createEditor()
{
    return new MovingSoundSourceEditor (*this);
}

void MovingSoundSourceProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate, padP->load() > 0.5f);
}

void MovingSoundSourceProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params MovingSoundSourceProcessor::readParams() const noexcept
{
    Params p;
    p.path.sx = startXP->load();
    p.path.sy = startYP->load();
    p.path.ex = endXP->load();
    p.path.ey = endYP->load();
    p.path.bend = bendP->load();
    p.trackTime = trackTimeP->load();
    p.sync = (int) syncP->load();
    p.centerPct = centerP->load();
    p.direction = (int) directionP->load();
    p.trigger = (int) triggerP->load();
    p.pad = padP->load() > 0.5f;
    p.trigThresholdDb = thresholdP->load();
    p.scaleMetres = scaleP->load();
    p.gainAmt = gainAmtP->load() * 0.01;
    p.panAmt = panAmtP->load() * 0.01;
    p.pitchAmt = pitchAmtP->load() * 0.01;
    p.airAmt = airP->load() * 0.01;
    p.reverbAmt = reverbAmtP->load() * 0.01;
    p.reverbTime = reverbTimeP->load();
    p.reverbBright = reverbBrightP->load() * 0.01;
    p.outGain = dsp::dbToGain (outGainP->load());
    p.mono = isMonoOn();
    return p;
}

void MovingSoundSourceProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    const Params p = readParams();
    const auto tempo = dsp::readHostTempo (getPlayHead());
    BlockMeters m;
    engine.process (p, tempo, buffer.getWritePointer (0), buffer.getWritePointer (1), n, m);
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (m.outPeak[1]));
}
} // namespace ofx::movingsoundsource
