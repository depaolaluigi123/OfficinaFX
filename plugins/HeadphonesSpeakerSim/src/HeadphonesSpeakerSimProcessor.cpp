#include "HeadphonesSpeakerSimProcessor.h"

#include "HeadphonesSpeakerSimEditor.h"
#include "HeadphonesSpeakerSimIds.h"
#include "HeadphonesSpeakerSimPresets.h"
#include "HeadphonesSpeakerSimStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::headphonesspeakersim
{
using namespace core;

juce::AudioProcessor::BusesProperties HeadphonesSpeakerSimProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout HeadphonesSpeakerSimProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::angle, "Angle", linearRange (20.0f, 90.0f, 0.1f), 60.0f, juce::String::fromUTF8 ("\xc2\xb0"), 0));
    l.add (makeFloat (ids::distance, "Distance", linearRange (0.5f, 4.0f, 0.01f), 1.5f, "m", 2));
    l.add (makeFloat (ids::room, "Room", linearRange (0.0f, 100.0f, 0.1f), 20.0f, "%", 0));
    l.add (makeFloat (ids::headSize, "Head size", linearRange (7.0f, 11.0f, 0.05f), 8.75f, "cm", 2));
    l.add (makeFloat (ids::bassTone, "Bass tone", linearRange (-6.0f, 6.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::amount, "Amount", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (makeChoice (ids::check, "Check", { "Stereo", "Mono", "Sides" }, kCheckStereo));
    l.add (makeFloat (ids::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

HeadphonesSpeakerSimProcessor::HeadphonesSpeakerSimProcessor()
    : OfxProcessor (makeBuses(), "HeadphonesSpeakerSim", createLayout()),
      presets (apvts, "HeadphonesSpeakerSim", makeFactoryPresets())
{
    registerStrings();
    pAngle = apvts.getRawParameterValue (ids::angle);
    pDistance = apvts.getRawParameterValue (ids::distance);
    pRoom = apvts.getRawParameterValue (ids::room);
    pHead = apvts.getRawParameterValue (ids::headSize);
    pBass = apvts.getRawParameterValue (ids::bassTone);
    pAmount = apvts.getRawParameterValue (ids::amount);
    pCheck = apvts.getRawParameterValue (ids::check);
    pOut = apvts.getRawParameterValue (ids::outGain);
}

juce::AudioProcessorEditor* HeadphonesSpeakerSimProcessor::createEditor()
{
    return new HeadphonesSpeakerSimEditor (*this);
}

Params HeadphonesSpeakerSimProcessor::readParams() const noexcept
{
    Params p;
    p.angleDeg = (double) pAngle->load();
    p.distance = (double) pDistance->load();
    p.room = (double) pRoom->load() * 0.01;
    p.headCm = (double) pHead->load();
    p.bassDb = (double) pBass->load();
    p.amount = (double) pAmount->load() * 0.01;
    p.outDb = (double) pOut->load();
    p.check = std::clamp ((int) std::lround ((double) pCheck->load()), 0, (int) kNumChecks - 1);
    return p;
}

void HeadphonesSpeakerSimProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());
    engine.reset();
    setLatencySamples (0);
}

void HeadphonesSpeakerSimProcessor::onHostReset() noexcept
{
    engine.setParams (readParams());
    engine.reset();
}

void HeadphonesSpeakerSimProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    const bool mono = isMonoOn();
    double peakIn[2] = { 0.0, 0.0 };
    for (int i = 0; i < n; ++i)
    {
        float l = std::isfinite (left[i]) ? left[i] : 0.0f;
        float r = std::isfinite (right[i]) ? right[i] : 0.0f;
        if (mono)
            l = r = 0.5f * (l + r);
        left[i] = l;
        right[i] = r;
        peakIn[0] = std::max (peakIn[0], (double) std::abs (l));
        peakIn[1] = std::max (peakIn[1], (double) std::abs (r));
    }

    engine.setParams (readParams());
    engine.process (left, right, n);

    double peakOut[2] = { 0.0, 0.0 };
    for (int i = 0; i < n; ++i)
    {
        if (mono)
            right[i] = left[i];
        peakOut[0] = std::max (peakOut[0], (double) std::abs (left[i]));
        peakOut[1] = std::max (peakOut[1], (double) std::abs (right[i]));
    }

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
}
} // namespace ofx::headphonesspeakersim
