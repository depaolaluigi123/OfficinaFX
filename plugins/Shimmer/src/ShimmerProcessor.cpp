#include "ShimmerProcessor.h"

#include "ShimmerEditor.h"
#include "ShimmerIds.h"
#include "ShimmerPresets.h"
#include "Sync.h"

#include <ofx/dsp/Math.h>

namespace ofx::shimmer
{
using namespace core;

juce::AudioProcessor::BusesProperties ShimmerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ShimmerProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout l;
    auto add = [&l] (const char* id, const char* name, juce::NormalisableRange<float> range, float def, int decimals, const char* unit)
    {
        const juce::String u (unit);
        l.add (makeFloat (id, name, range, def, {}, decimals, [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; }));
    };
    add (i::pitchA, "Voice A interval", linearRange (-12.0f, 24.0f, 1.0f), 12.0f, 0, "st");
    add (i::fineA, "Voice A fine", linearRange (-50.0f, 50.0f, 1.0f), 0.0f, 0, "ct");
    add (i::levelA, "Voice A level", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::pitchB, "Voice B interval", linearRange (-12.0f, 24.0f, 1.0f), 7.0f, 0, "st");
    add (i::fineB, "Voice B fine", linearRange (-50.0f, 50.0f, 1.0f), 0.0f, 0, "ct");
    add (i::levelB, "Voice B level", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (i::amount, "Shimmer amount", linearRange (0.0f, 100.0f, 0.1f), 40.0f, 0, "%");
    add (i::build, "Build-up delay", linearRange (0.0f, 1000.0f, 1.0f), 0.0f, 0, "ms");
    add (i::decay, "Decay", logRange (0.6f, 60.0f), 2.7f, 1, "s");
    add (i::size, "Size", linearRange (0.5f, 2.0f, 0.01f), 1.2f, 2, "x");
    add (i::preDelay, "Pre delay", linearRange (0.0f, 500.0f, 1.0f), 0.0f, 0, "ms");
    l.add (makeChoice (i::preSync, "Pre delay sync", sync::choices(), 0));
    add (i::diffusion, "Diffusion", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (i::dampLow, "Low damping", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (i::dampHigh, "High damping", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (i::modDepth, "Modulation depth", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (i::modRate, "Modulation rate", logRange (0.1f, 3.0f), 0.7f, 2, "Hz");
    l.add (makeBool (i::freeze, "Freeze", false));
    add (i::tone, "Tone", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (i::duck, "Ducking", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (i::width, "Width", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 30.0f, 0, "%");
    return l;
}

ShimmerProcessor::ShimmerProcessor()
    : OfxProcessor (makeBuses(), "Shimmer", createLayout()),
      presets (apvts, "Shimmer", makeFactoryPresets())
{
    registerStrings();
}

juce::AudioProcessorEditor* ShimmerProcessor::createEditor()
{
    return new ShimmerEditor (*this);
}

double ShimmerProcessor::getTailLengthSeconds() const
{
    return apvts.getRawParameterValue (ids::freeze)->load() > 0.5f ? 600.0 : 2.0 * (double) apvts.getRawParameterValue (ids::decay)->load() + 1.0;
}

void ShimmerProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

void ShimmerProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params ShimmerProcessor::readParams (double bpm) const noexcept
{
    namespace i = ids;
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    Params p;
    p.pitch[0] = get (i::pitchA) + get (i::fineA) * 0.01;
    p.pitch[1] = get (i::pitchB) + get (i::fineB) * 0.01;
    p.level[0] = get (i::levelA) * 0.01;
    p.level[1] = get (i::levelB) * 0.01;
    p.amount = get (i::amount) * 0.01;
    p.buildSeconds = get (i::build) * 0.001;
    p.decay = get (i::decay);
    p.size = get (i::size);
    const int s = (int) std::lround (get (i::preSync));
    p.preSeconds = s == 0 ? get (i::preDelay) * 0.001 : std::min (2.0, sync::beats (s) * 60.0 / std::max (1.0, bpm));
    p.diffusion = get (i::diffusion) * 0.01;
    p.dampLow = get (i::dampLow) * 0.01;
    p.dampHigh = get (i::dampHigh) * 0.01;
    p.modDepth = get (i::modDepth) * 0.01;
    p.modRate = get (i::modRate);
    p.freeze = get (i::freeze) > 0.5;
    p.tone = get (i::tone) * 0.01;
    p.duck = get (i::duck) * 0.01;
    p.width = get (i::width) * 0.01;
    p.mix = get (i::mix) * 0.01;
    p.mono = isMonoOn();
    return p;
}

void ShimmerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    const auto tempo = dsp::readHostTempo (getPlayHead());
    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    engine.process (readParams (tempo.bpm), buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    meters.holdMax (kMeterOutL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    returnLevel.store ((float) engine.returnLevel());
}
} // namespace ofx::shimmer
