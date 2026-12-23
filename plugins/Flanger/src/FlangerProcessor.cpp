#include "FlangerProcessor.h"

#include "FlangerEditor.h"
#include "FlangerIds.h"
#include "FlangerPresets.h"
#include "FlangerStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::flanger
{
using namespace core;

juce::AudioProcessor::BusesProperties FlangerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout FlangerProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto hz = [] (float v, int) { return formatFrequency (v); };

    layout.add (makeFloat (i::delay, "Delay", logRange (0.1f, 20.0f), 2.0f, {}, 2, ms, parseMilliseconds));
    layout.add (makeFloat (i::depth, "Depth", linearRange (0.0f, 100.0f, 0.1f), 60.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::rate, "Rate", logRange (0.01f, 20.0f), 0.4f, {}, 2, util::unitText (2, "Hz")));
    layout.add (makeChoice (i::sync, "Sync", util::syncChoices(), 0));
    layout.add (makeChoice (i::waveform, "Waveform", { "Sine", "Triangle", "Exp", "Random" }, kSine));
    layout.add (makeFloat (i::feedback, "Feedback", linearRange (-99.0f, 99.0f, 0.1f), 40.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeBool (i::invertMix, "Invert Mix", false));
    layout.add (makeFloat (i::stereo, "Stereo", linearRange (0.0f, 180.0f, 1.0f), 90.0f, {}, 0, util::unitText (0, "deg")));
    layout.add (makeBool (i::independentLR, "Independent L/R", false));
    layout.add (makeFloat (i::rateR, "Rate R", logRange (0.01f, 20.0f), 0.5f, {}, 2, util::unitText (2, "Hz")));
    layout.add (makeFloat (i::depthR, "Depth R", linearRange (0.0f, 100.0f, 0.1f), 60.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeFloat (i::feedbackR, "Feedback R", linearRange (-99.0f, 99.0f, 0.1f), 40.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeBool (i::filterOn, "Filter On", false));
    layout.add (makeChoice (i::filterType, "Filter Type", { "Low-pass", "High-pass" }, kLowPass));
    layout.add (makeFloat (i::filterFreq, "Filter Freq", logRange (40.0f, 18000.0f), 6000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeBool (i::tapeMode, "Tape Mode", false));
    layout.add (makeBool (i::stop, "Stop", false));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 50.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::gain, "Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::unitText (1, "dB")));
    return layout;
}

FlangerProcessor::FlangerProcessor()
    : OfxProcessor (makeBuses(), "Flanger", createLayout()),
      presets (apvts, "Flanger", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    delayP = get (i::delay);
    depthP = get (i::depth);
    rateP = get (i::rate);
    syncP = get (i::sync);
    waveformP = get (i::waveform);
    feedbackP = get (i::feedback);
    invertP = get (i::invertMix);
    stereoP = get (i::stereo);
    independentP = get (i::independentLR);
    rateRP = get (i::rateR);
    depthRP = get (i::depthR);
    feedbackRP = get (i::feedbackR);
    filterOnP = get (i::filterOn);
    filterTypeP = get (i::filterType);
    filterFreqP = get (i::filterFreq);
    tapeP = get (i::tapeMode);
    stopP = get (i::stop);
    mixP = get (i::mix);
    gainP = get (i::gain);
    monoP = get (i::mono);
}

juce::AudioProcessorEditor* FlangerProcessor::createEditor()
{
    return new FlangerEditor (*this);
}

void FlangerProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void FlangerProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params FlangerProcessor::readParams() const noexcept
{
    Params p;
    p.delayMs = delayP->load();
    p.depth = depthP->load() * 0.01;
    p.rate = rateP->load();
    p.sync = (int) syncP->load();
    p.waveform = (int) waveformP->load();
    p.feedback = feedbackP->load() * 0.01;
    p.invertMix = invertP->load() > 0.5f;
    p.stereoDegrees = stereoP->load();
    p.independent = independentP->load() > 0.5f;
    p.rateR = rateRP->load();
    p.depthR = depthRP->load() * 0.01;
    p.feedbackR = feedbackRP->load() * 0.01;
    p.filterOn = filterOnP->load() > 0.5f;
    p.filterType = (int) filterTypeP->load();
    p.filterFreq = filterFreqP->load();
    p.tapeMode = tapeP->load() > 0.5f;
    p.stop = stopP->load() > 0.5f;
    p.mix = mixP->load() * 0.01;
    p.gain = dsp::dbToGain (gainP->load());
    p.mono = monoP->load() > 0.5f;
    return p;
}

void FlangerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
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
} // namespace ofx::flanger