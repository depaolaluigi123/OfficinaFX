#include "TransientShaperProcessor.h"

#include "TransientShaperEditor.h"
#include "TransientShaperIds.h"
#include "TransientShaperPresets.h"
#include "TransientShaperStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::transientshaper
{
using namespace core;

juce::AudioProcessor::BusesProperties TransientShaperProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout TransientShaperProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };

    layout.add (makeChoice (i::mode, "Mode", { "Wide", "Multiband" }, kWide));
    layout.add (makeFloat (i::attack, "Attack", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::attackSens, "Attack Sens", linearRange (0.0f, 100.0f, 1.0f), 70.0f, {}, 0, pct));
    layout.add (makeFloat (i::attackDuration, "Attack Length", logRange (1.0f, 100.0f), 10.0f, {}, 1,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeChoice (i::attackShape, "Attack Curve", { "Sharp", "Medium", "Soft" }, kMedium));
    layout.add (makeFloat (i::sustain, "Sustain", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::sustainSens, "Sustain Sens", linearRange (0.0f, 100.0f, 1.0f), 70.0f, {}, 0, pct));
    layout.add (makeFloat (i::sustainDuration, "Sustain Length", logRange (20.0f, 2000.0f), 300.0f, {}, 0,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeChoice (i::sustainShape, "Sustain Curve", { "Sharp", "Medium", "Soft" }, kMedium));

    const float xoverDefaults[3] = { 150.0f, 1200.0f, 6000.0f };
    for (int k = 0; k < 3; ++k)
        layout.add (makeFloat (i::xover[k], ("Crossover " + juce::String (k + 1)).toRawUTF8(), logRange (20.0f, 20000.0f),
                               xoverDefaults[k], {}, 0, [] (float v, int) { return formatFrequency (v); }, parseFrequency));

    for (int k = 0; k < 4; ++k)
    {
        layout.add (makeBool (i::bandOn[k], ("Band " + juce::String (k + 1) + " On").toRawUTF8(), true));
        layout.add (makeFloat (i::bandAttack[k], ("Band " + juce::String (k + 1) + " Attack").toRawUTF8(),
                               linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
        layout.add (makeFloat (i::bandSustain[k], ("Band " + juce::String (k + 1) + " Sustain").toRawUTF8(),
                               linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    }

    layout.add (makeChoice (i::guard, "Output Protection", { "Off", "Soft clip", "Limiter" }, kGuardOff));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeChoice (i::listen, "Listen", { "Off", "Attack only", "Sustain only" }, kListenOff));
    return layout;
}

TransientShaperProcessor::TransientShaperProcessor()
    : OfxProcessor (makeBuses(), "TransientShaper", createLayout()),
      presets (apvts, "TransientShaper", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw.mode = get (i::mode);
    raw.attack = get (i::attack);
    raw.attackSens = get (i::attackSens);
    raw.attackDuration = get (i::attackDuration);
    raw.attackShape = get (i::attackShape);
    raw.sustain = get (i::sustain);
    raw.sustainSens = get (i::sustainSens);
    raw.sustainDuration = get (i::sustainDuration);
    raw.sustainShape = get (i::sustainShape);
    raw.guard = get (i::guard);
    raw.mix = get (i::mix);
    raw.outGain = get (i::outGain);
    raw.listen = get (i::listen);
    raw.mono = get (suite_ids::mono);
    for (int k = 0; k < 3; ++k)
        raw.xover[k] = get (i::xover[k]);
    for (int k = 0; k < 4; ++k)
    {
        raw.bandOn[k] = get (i::bandOn[k]);
        raw.bandAttack[k] = get (i::bandAttack[k]);
        raw.bandSustain[k] = get (i::bandSustain[k]);
    }
}

juce::AudioProcessorEditor* TransientShaperProcessor::createEditor()
{
    return new TransientShaperEditor (*this);
}

void TransientShaperProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

Params TransientShaperProcessor::readParams() const noexcept
{
    Params p;
    p.mode = (int) raw.mode->load();
    p.attack = raw.attack->load();
    p.attackSens = raw.attackSens->load();
    p.attackDuration = raw.attackDuration->load();
    p.attackShape = (int) raw.attackShape->load();
    p.sustain = raw.sustain->load();
    p.sustainSens = raw.sustainSens->load();
    p.sustainDuration = raw.sustainDuration->load();
    p.sustainShape = (int) raw.sustainShape->load();
    for (int k = 0; k < 3; ++k)
        p.xover[k] = raw.xover[k]->load();
    for (int k = 0; k < 4; ++k)
    {
        p.bandOn[k] = raw.bandOn[k]->load() > 0.5f;
        p.bandAttack[k] = raw.bandAttack[k]->load();
        p.bandSustain[k] = raw.bandSustain[k]->load();
    }
    p.guard = (int) raw.guard->load();
    p.mix = raw.mix->load();
    p.outGain = raw.outGain->load();
    p.listen = (int) raw.listen->load();
    p.mono = raw.mono->load() > 0.5f;
    return p;
}

void TransientShaperProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const Params p = readParams();
    BlockMeters m;
    engine.process (p, buffer.getWritePointer (0), buffer.getWritePointer (1), n, m);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
    meters.holdMax (kMeterAttackGain, (float) m.attackGainDb);
    meters.holdMax (kMeterSustainGain, (float) m.sustainGainDb);
}
} // namespace ofx::transientshaper
