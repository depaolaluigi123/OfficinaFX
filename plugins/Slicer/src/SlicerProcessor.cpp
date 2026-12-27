#include "SlicerProcessor.h"

#include "SlicerEditor.h"
#include "SlicerPatterns.h"
#include "SlicerPresets.h"
#include "Sync.h"

#include <ofx/dsp/Math.h>

namespace ofx::slicer
{
using namespace core;

juce::AudioProcessor::BusesProperties SlicerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout SlicerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto add = [&l] (const juce::String& id, const juce::String& name, juce::NormalisableRange<float> range, float def, int decimals,
                     const char* unit)
    {
        const juce::String u (unit);
        l.add (makeFloat (id.toRawUTF8(), name.toRawUTF8(), range, def, {}, decimals,
                          [decimals, u] (float v, int) { return (juce::String (v, decimals) + " " + u).trimEnd(); }));
    };
    juce::StringArray patterns;
    for (auto* name : kPatternNames)
        patterns.add (name);
    patterns.add ("Custom");
    l.add (makeChoice (ids::pattern, "Pattern", patterns, 0));
    add (ids::length, "Steps", linearRange (1.0f, (float) kSteps, 1.0f), 16.0f, 0, "");
    l.add (makeChoice (ids::sync, "Step length", sync::choices(), 7)); // 1/16
    add (ids::rate, "Free rate", logRange (0.5f, 40.0f), 8.0f, 2, "Hz");
    add (ids::swing, "Swing", linearRange (0.0f, 75.0f, 1.0f), 0.0f, 0, "%");
    add (ids::gate, "Gate length", linearRange (5.0f, 100.0f, 0.1f), 62.0f, 0, "%");
    add (ids::attack, "Attack", logRange (0.5f, 200.0f), 8.0f, 1, "ms");
    add (ids::release, "Release", logRange (0.5f, 500.0f), 8.0f, 1, "ms");
    add (ids::depth, "Depth", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    l.add (makeBool (ids::panOn, "Pan lane", false));
    l.add (makeBool (ids::filterOn, "Filter lane", false));
    add (ids::resonance, "Filter resonance", linearRange (0.0f, 100.0f, 0.1f), 20.0f, 0, "%");
    add (ids::accent, "Accent", linearRange (0.0f, 9.0f, 0.1f), 3.0f, 1, "dB");
    l.add (makeChoice (ids::retrigger, "Retrigger", { "Host", "Input" }, kByHost));
    add (ids::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (ids::output, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, 1, "dB");
    for (int s = 0; s < kSteps; ++s)
    {
        const juce::String n = "Step " + juce::String (s + 1) + " ";
        add (ids::step (ids::level, s), n + "level", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
        l.add (makeBool (ids::step (ids::tie, s).toRawUTF8(), (n + "tie").toRawUTF8(), false));
        add (ids::step (ids::chance, s), n + "probability", linearRange (0.0f, 100.0f, 1.0f), 100.0f, 0, "%");
        add (ids::step (ids::pan, s), n + "pan", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, 0, "%");
        add (ids::step (ids::filter, s), n + "filter", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
        l.add (makeBool (ids::step (ids::mark, s).toRawUTF8(), (n + "accent").toRawUTF8(), false));
    }
    return l;
}

SlicerProcessor::SlicerProcessor()
    : OfxProcessor (makeBuses(), "Slicer", createLayout()),
      presets (apvts, "Slicer", makeFactoryPresets())
{
    registerStrings();
    for (int s = 0; s < kSteps; ++s)
    {
        auto get = [this, s] (const char* lane) { return apvts.getRawParameterValue (ids::step (lane, s)); };
        raw[s] = { get (ids::level), get (ids::tie), get (ids::chance), get (ids::pan), get (ids::filter), get (ids::mark) };
    }
}

juce::AudioProcessorEditor* SlicerProcessor::createEditor()
{
    return new SlicerEditor (*this);
}

void SlicerProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

void SlicerProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params SlicerProcessor::readParams() const noexcept
{
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    Params p;
    const int pattern = (int) std::lround (get (ids::pattern));
    for (int s = 0; s < kSteps; ++s)
    {
        auto& d = p.step[s];
        if (pattern < kPatterns)
        {
            const Step ready = patternStep (pattern, s);
            d.level = ready.level;
            d.tie = ready.tie;
        }
        else
        {
            d.level = raw[s].level->load() * 0.01f;
            d.tie = raw[s].tie->load() > 0.5f;
        }
        d.chance = raw[s].chance->load() * 0.01f;
        d.pan = raw[s].pan->load() * 0.01f;
        d.filter = raw[s].filter->load() * 0.01f;
        d.accent = raw[s].mark->load() > 0.5f;
    }
    p.length = (int) std::lround (get (ids::length));
    const int division = (int) std::lround (get (ids::sync));
    if (division > 0)
        p.stepBeats = sync::beats (division);
    else
        p.freeHz = get (ids::rate);
    p.swing = get (ids::swing) * 0.01;
    p.gate = get (ids::gate) * 0.01;
    p.attackSeconds = get (ids::attack) * 0.001;
    p.releaseSeconds = get (ids::release) * 0.001;
    p.depth = get (ids::depth) * 0.01;
    p.panOn = get (ids::panOn) > 0.5;
    p.filterOn = get (ids::filterOn) > 0.5;
    p.resonance = get (ids::resonance) * 0.01;
    p.accentDb = get (ids::accent);
    p.retrigger = (int) std::lround (get (ids::retrigger));
    p.mix = get (ids::mix) * 0.01;
    p.outGain = dsp::dbToGain (get (ids::output));
    p.mono = isMonoOn();
    return p;
}

void SlicerProcessor::makeCustom()
{
    const int pattern = (int) std::lround (apvts.getRawParameterValue (ids::pattern)->load());
    if (pattern >= kPatterns)
        return;
    auto set = [this] (const juce::String& id, float value)
    {
        auto* p = apvts.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    };
    for (int s = 0; s < kSteps; ++s)
    {
        const Step ready = patternStep (pattern, s);
        set (ids::step (ids::level, s), ready.level * 100.0f);
        set (ids::step (ids::tie, s), ready.tie ? 1.0f : 0.0f);
    }
    set (ids::pattern, (float) kCustom);
}

void SlicerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    const auto tempo = dsp::readHostTempo (getPlayHead());
    const auto p = readParams();
    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    engine.process (p, tempo, buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    meters.holdMax (kMeterOutL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    currentStep.store (engine.currentStep());
}
} // namespace ofx::slicer
