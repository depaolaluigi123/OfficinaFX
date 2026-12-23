#include "ConsoleSaturationProcessor.h"

#include "ConsoleSaturationEditor.h"
#include "ConsoleSaturationIds.h"
#include "ConsoleSaturationPresets.h"
#include "ConsoleSaturationStrings.h"

namespace ofx::consolesaturation
{
using namespace core;

namespace
{
    TextFn unitText (int decimals, const char* unit)
    {
        return [decimals, u = juce::String (unit)] (float v, int) { return juce::String (v, decimals) + " " + u; };
    }
} // namespace

juce::AudioProcessor::BusesProperties ConsoleSaturationProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ConsoleSaturationProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto db = unitText (1, "dB");
    const auto pc = unitText (0, "%");
    layout.add (makeChoice (i::model, "Model", { "Clean console", "Warm console", "Bright console", "Tube amp" }, kClean));
    layout.add (makeFloat (i::drive, "Drive", linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pc));
    layout.add (makeFloat (i::inputTrim, "Input Trim", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, {}, 1, db));
    layout.add (makeFloat (i::outputTrim, "Output Trim", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, {}, 1, db));
    layout.add (makeFloat (i::noise, "Noise", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::crosstalk, "Crosstalk", linearRange (-40.0f, 0.0f, 0.1f), -40.0f, {}, 1,
                           [] (float v, int) { return v <= kCrosstalkOff ? juce::String ("Off") : juce::String (v, 1) + " dB"; },
                           [] (const juce::String& t) { return t.containsIgnoreCase ("off") ? kCrosstalkOff : t.getFloatValue(); }));
    layout.add (makeFloat (i::variation, "Variation", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeChoice (i::style, "Style", { "Subtle", "Mojo" }, kSubtle));
    layout.add (makeFloat (i::highPass, "High-pass", linearRange (0.0f, 120.0f, 1.0f), 0.0f, {}, 0,
                           [] (float v, int) { return v < kHighPassMin ? juce::String ("Off") : juce::String ((int) v) + " Hz"; },
                           [] (const juce::String& t) { return t.containsIgnoreCase ("off") ? 0.0f : t.getFloatValue(); }));
    layout.add (makeFloat (i::toneLow, "Tone Low", linearRange (-10.0f, 10.0f, 0.1f), 0.0f, {}, 1, db));
    layout.add (makeFloat (i::toneHigh, "Tone High", linearRange (-10.0f, 10.0f, 0.1f), 0.0f, {}, 1, db));
    layout.add (makeFloat (i::bassLift, "Bass Lift", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::spread, "Spread", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 1.0f), 100.0f, {}, 0, pc));
    return layout;
}

ConsoleSaturationProcessor::ConsoleSaturationProcessor()
    : OfxProcessor (makeBuses(), "ConsoleSaturation", createLayout()),
      presets (apvts, "ConsoleSaturation", makeFactoryPresets())
{
    registerStrings();
    namespace i = ids;
    modelP = apvts.getRawParameterValue (i::model);
    driveP = apvts.getRawParameterValue (i::drive);
    inTrimP = apvts.getRawParameterValue (i::inputTrim);
    outTrimP = apvts.getRawParameterValue (i::outputTrim);
    noiseP = apvts.getRawParameterValue (i::noise);
    crosstalkP = apvts.getRawParameterValue (i::crosstalk);
    variationP = apvts.getRawParameterValue (i::variation);
    styleP = apvts.getRawParameterValue (i::style);
    highPassP = apvts.getRawParameterValue (i::highPass);
    toneLowP = apvts.getRawParameterValue (i::toneLow);
    toneHighP = apvts.getRawParameterValue (i::toneHigh);
    bassLiftP = apvts.getRawParameterValue (i::bassLift);
    spreadP = apvts.getRawParameterValue (i::spread);
    mixP = apvts.getRawParameterValue (i::mix);
}

juce::AudioProcessorEditor* ConsoleSaturationProcessor::createEditor()
{
    return new ConsoleSaturationEditor (*this);
}

void ConsoleSaturationProcessor::prepareDsp (double fs, int maxBlockSize)
{
    engine.prepare (fs, maxBlockSize);
    setLatencySamples (engine.getLatency());
}

void ConsoleSaturationProcessor::onHostReset() noexcept
{
    engine.reset();
}

void ConsoleSaturationProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    Params p;
    p.model = (int) modelP->load();
    p.style = (int) styleP->load();
    p.drive = driveP->load();
    p.inputDb = inTrimP->load();
    p.outputDb = outTrimP->load();
    p.noise = noiseP->load();
    p.crosstalkDb = crosstalkP->load();
    p.variation = variationP->load();
    p.highPass = highPassP->load();
    p.toneLow = toneLowP->load();
    p.toneHigh = toneHighP->load();
    p.bassLift = bassLiftP->load();
    p.spread = spreadP->load();
    p.mix = mixP->load();
    p.mono = isMonoOn();
    BlockResult res;
    engine.process (buffer, p, res);

    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getReadPointer (1);
    bool ok = true;
    for (int i = 0; i < n; ++i)
        ok = ok && std::isfinite (l[i]) && std::isfinite (r[i]);
    if (! ok)
    {
        engine.reset();
        buffer.clear();
        return;
    }
    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (res.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (res.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (res.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (res.outPeak[1]));
    meters.holdMax (kMeterDrive, res.driveDb);
}
} // namespace ofx::consolesaturation
