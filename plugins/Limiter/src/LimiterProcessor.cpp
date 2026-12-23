#include "LimiterProcessor.h"

#include "LimiterEditor.h"
#include "LimiterIds.h"
#include "LimiterPresets.h"
#include "LimiterStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::limiter
{
using namespace core;

juce::AudioProcessor::BusesProperties LimiterProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout LimiterProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto freq = [] (float v, int) { return formatFrequency (v); };
    const auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };

    layout.add (makeChoice (i::mode, "Mode", { "Single", "Multiband" }, kSingle));
    layout.add (makeFloat (i::threshold, "Threshold", linearRange (-50.0f, 0.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (i::ceiling, "Ceiling", linearRange (-30.0f, 0.0f, 0.1f), -0.3f, "dB", 1));
    layout.add (makeBool (i::linkFaders, "Link Faders", false));
    layout.add (makeFloat (i::release, "Release", logRange (0.1f, 1000.0f), 30.0f, {}, 1,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeChoice (i::autoRelease, "Auto Release", { "Off", "Smooth", "Fast" }, kAutoOff));
    layout.add (makeChoice (i::character, "Character", { "Transparent", "Punchy", "Warm" }, kTransparent));
    layout.add (makeBool (i::truePeak, "True Peak", false));
    layout.add (makeFloat (i::softKnee, "Soft Knee", linearRange (0.0f, 6.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (i::enhance, "Enhance", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeBool (i::autoGain, "Auto Gain", false));
    layout.add (makeChoice (i::ditherBits, "Dither Bits", { "Off", "24", "20", "16" }, kDitherOff));
    layout.add (makeChoice (i::ditherShape, "Dither Shape", { "TPDF flat", "Shaped 1", "Shaped 2" }, kTpdfFlat));
    layout.add (makeFloat (i::bandsN, "Bands", linearRange (3.0f, 5.0f, 1.0f), 4.0f, {}, 0));

    const float xoverDefaults[4] = { 120.0f, 800.0f, 4000.0f, 10000.0f };
    for (int k = 0; k < 4; ++k)
        layout.add (makeFloat (i::xover[k], ("Crossover " + juce::String (k + 1)).toRawUTF8(), logRange (20.0f, 20000.0f),
                               xoverDefaults[k], {}, 0, freq, parseFrequency));

    for (int k = 0; k < 5; ++k)
    {
        const juce::String n (k + 1);
        layout.add (makeFloat (i::bandGain[k], ("Band " + n + " Gain").toRawUTF8(), linearRange (-12.0f, 12.0f, 0.1f),
                               0.0f, "dB", 1));
        layout.add (makeFloat (i::bandRelease[k], ("Band " + n + " Release").toRawUTF8(), logRange (0.25f, 4.0f), 1.0f, {},
                               2, [] (float v, int) { return "x" + juce::String (v, 2); },
                               [] (const juce::String& t) { return t.replace ("x", "").getFloatValue(); }));
        layout.add (makeFloat (i::bandPriority[k], ("Band " + n + " Priority").toRawUTF8(),
                               linearRange (0.0f, 100.0f, 1.0f), 100.0f, {}, 0, pct));
        layout.add (makeBool (i::bandSolo[k], ("Band " + n + " Solo").toRawUTF8(), false));
    }
    return layout;
}

LimiterProcessor::LimiterProcessor()
    : OfxProcessor (makeBuses(), "Limiter", createLayout()),
      presets (apvts, "Limiter", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw.mode = get (i::mode);
    raw.threshold = get (i::threshold);
    raw.ceiling = get (i::ceiling);
    raw.linkFaders = get (i::linkFaders);
    raw.release = get (i::release);
    raw.autoRelease = get (i::autoRelease);
    raw.character = get (i::character);
    raw.truePeak = get (i::truePeak);
    raw.softKnee = get (i::softKnee);
    raw.enhance = get (i::enhance);
    raw.autoGain = get (i::autoGain);
    raw.ditherBits = get (i::ditherBits);
    raw.ditherShape = get (i::ditherShape);
    raw.bandsN = get (i::bandsN);
    raw.mono = get (suite_ids::mono);
    for (int k = 0; k < 4; ++k)
        raw.xover[k] = get (i::xover[k]);
    for (int k = 0; k < 5; ++k)
    {
        raw.bandGain[k] = get (i::bandGain[k]);
        raw.bandRelease[k] = get (i::bandRelease[k]);
        raw.bandPriority[k] = get (i::bandPriority[k]);
        raw.bandSolo[k] = get (i::bandSolo[k]);
    }

    for (auto* id : { ids::mode, ids::character, ids::truePeak })
        apvts.addParameterListener (id, this);
}

LimiterProcessor::~LimiterProcessor()
{
    for (auto* id : { ids::mode, ids::character, ids::truePeak })
        apvts.removeParameterListener (id, this);
}

juce::AudioProcessorEditor* LimiterProcessor::createEditor()
{
    return new LimiterEditor (*this);
}

int LimiterProcessor::computeLatency() const noexcept
{
    return Engine::latencySamples ((int) raw.mode->load(), (int) raw.character->load(), raw.truePeak->load() > 0.5f,
                                   currentSampleRate);
}

void LimiterProcessor::parameterChanged (const juce::String&, float)
{
    setLatencySamples (computeLatency());
}

void LimiterProcessor::prepareDsp (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (computeLatency());
}

void LimiterProcessor::onHostReset() noexcept
{
    // limiters (lookahead audio, windows, gain state), crossovers, dither, true-peak detectors
    engine.reset();
}

Params LimiterProcessor::readParams() const noexcept
{
    Params p;
    p.mode = (int) raw.mode->load();
    p.threshold = raw.threshold->load();
    p.ceiling = raw.ceiling->load();
    p.linkFaders = raw.linkFaders->load() > 0.5f;
    p.release = raw.release->load();
    p.autoRelease = (int) raw.autoRelease->load();
    p.character = (int) raw.character->load();
    p.truePeak = raw.truePeak->load() > 0.5f;
    p.softKnee = raw.softKnee->load();
    p.enhance = raw.enhance->load();
    p.autoGain = raw.autoGain->load() > 0.5f;
    p.ditherBits = (int) raw.ditherBits->load();
    p.ditherShape = (int) raw.ditherShape->load();
    p.bandsN = juce::roundToInt (raw.bandsN->load());
    p.mono = raw.mono->load() > 0.5f;
    for (int k = 0; k < 4; ++k)
        p.xover[k] = raw.xover[k]->load();
    for (int k = 0; k < 5; ++k)
    {
        p.bandGain[k] = raw.bandGain[k]->load();
        p.bandRelease[k] = raw.bandRelease[k]->load();
        p.bandPriority[k] = raw.bandPriority[k]->load();
        p.bandSolo[k] = raw.bandSolo[k]->load() > 0.5f;
    }
    return p;
}

void LimiterProcessor::processDsp (juce::AudioBuffer<float>& buffer)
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
    meters.holdMax (kMeterReduction, (float) m.reductionDb);
    meters.holdMax (kMeterTruePeak, (float) gainToDb (m.truePeak));
    for (int b = 0; b < 5; ++b)
        meters.holdMax (kMeterBand0 + b, (float) m.bandReductionDb[b]);
}
} // namespace ofx::limiter
