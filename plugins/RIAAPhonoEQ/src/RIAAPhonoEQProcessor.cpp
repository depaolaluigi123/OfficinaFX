#include "RIAAPhonoEQProcessor.h"

#include "RIAAPhonoEQEditor.h"
#include "RIAAPhonoEQIds.h"
#include "RIAAPhonoEQPresets.h"
#include "RIAAPhonoEQStrings.h"

namespace ofx::riaaphonoeq
{
using namespace core;

juce::AudioProcessor::BusesProperties RiaaProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout RiaaProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    layout.add (makeChoice (ids::mode, "Mode", { "Playback", "Record", "Off" }, kPlayback));
    layout.add (makeChoice (ids::curve, "Curve", { "RIAA", "RIAA + IEC" }, kRiaa));
    layout.add (makeFloat (ids::gain, "Gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return layout;
}

RiaaProcessor::RiaaProcessor()
    : OfxProcessor (makeBuses(), "RIAAPhonoEQ", createLayout()),
      presets (apvts, "RIAAPhonoEQ", makeFactoryPresets())
{
    registerStrings();
    modeP = apvts.getRawParameterValue (ids::mode);
    curveP = apvts.getRawParameterValue (ids::curve);
    gainP = apvts.getRawParameterValue (ids::gain);
    curveEngine.prepare (44100.0);
}

juce::AudioProcessorEditor* RiaaProcessor::createEditor()
{
    return new RiaaEditor (*this);
}

void RiaaProcessor::prepareDsp (double fs, int)
{
    sampleRate = fs;
    engine.prepare (fs);
    curveEngine.prepare (fs);
}

void RiaaProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    float peakIn[2] = { 0.0f, 0.0f }, peakOut[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        peakIn[0] = std::max (peakIn[0], std::abs (l[i]));
        peakIn[1] = std::max (peakIn[1], std::abs (r[i]));
    }

    RiaaEngine::Params p;
    p.mode = (int) modeP->load();
    p.curve = (int) curveP->load();
    p.gainDb = gainP->load();
    p.mono = isMonoOn();
    engine.process (l, r, n, p);

    bool ok = true;
    for (int i = 0; i < n; ++i)
        ok = ok && std::isfinite (l[i]) && std::isfinite (r[i]);
    if (! ok)
    {
        engine.reset();
        buffer.clear();
        return;
    }
    for (int i = 0; i < n; ++i)
    {
        peakOut[0] = std::max (peakOut[0], std::abs (l[i]));
        peakOut[1] = std::max (peakOut[1], std::abs (r[i]));
    }
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
}
} // namespace ofx::riaaphonoeq
