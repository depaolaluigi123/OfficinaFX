#include "DriveProcessor.h"

#include "DriveEditor.h"
#include "DriveIds.h"
#include "DrivePresets.h"
#include "DriveStrings.h"

namespace ofx::drive
{
using namespace core;

namespace
{
    TextFn unitText (int decimals, const char* unit)
    {
        return [decimals, u = juce::String (unit)] (float v, int) { return juce::String (v, decimals) + " " + u; };
    }
} // namespace

juce::AudioProcessor::BusesProperties DriveProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout DriveProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto db = unitText (1, "dB");
    const auto pc = unitText (0, "%");
    const auto hz = [] (float v, int) { return formatFrequency (v); };
    layout.add (makeChoice (i::bands, "Bands", { "1 band", "4 bands" }, kOneBand));
    layout.add (makeChoice (i::shape, "Shape", { "Tube", "Tape", "Transistor", "Fuzz", "Fold", "Rectify" }, kTube));
    layout.add (makeFloat (i::harmonics, "Harmonics", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::tone, "Tone", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 1.0f), 100.0f, {}, 0, pc));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, db));
    layout.add (makeBool (i::autoGain, "Auto Gain", true));
    layout.add (makeFloat (i::crossover (1).c_str(), "Crossover 1", logRange (40.0f, 400.0f), 120.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::crossover (2).c_str(), "Crossover 2", logRange (200.0f, 3000.0f), 800.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::crossover (3).c_str(), "Crossover 3", logRange (1500.0f, 12000.0f), 5000.0f, {}, 0, hz, parseFrequency));
    for (int k = 1; k <= kMaxBands; ++k)
    {
        const auto n = juce::String (k);
        layout.add (makeFloat (i::driveK (k).c_str(), ("Drive " + n).toRawUTF8(), linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pc));
        layout.add (makeFloat (i::postK (k).c_str(), ("Post " + n).toRawUTF8(), linearRange (-12.0f, 12.0f, 0.1f), 0.0f, {}, 1, db));
    }
    return layout;
}

DriveProcessor::DriveProcessor()
    : OfxProcessor (makeBuses(), "Drive", createLayout()),
      presets (apvts, "Drive", makeFactoryPresets())
{
    registerStrings();
    namespace i = ids;
    auto get = [this] (const std::string& id) { return apvts.getRawParameterValue (id.c_str()); };
    bandsP = get (i::bands);
    shapeP = get (i::shape);
    harmonicsP = get (i::harmonics);
    toneP = get (i::tone);
    mixP = get (i::mix);
    outGainP = get (i::outGain);
    autoGainP = get (i::autoGain);
    for (int k = 0; k < 3; ++k)
        crossoverP[k] = get (i::crossover (k + 1));
    for (int k = 0; k < kMaxBands; ++k)
    {
        driveP[k] = get (i::driveK (k + 1));
        postP[k] = get (i::postK (k + 1));
    }
}

juce::AudioProcessorEditor* DriveProcessor::createEditor()
{
    return new DriveEditor (*this);
}

void DriveProcessor::prepareDsp (double fs, int maxBlockSize)
{
    engine.prepare (fs, maxBlockSize);
    setLatencySamples (engine.getLatency());
}

void DriveProcessor::onHostReset() noexcept
{
    engine.reset();
}

void DriveProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    Params p;
    p.bands = (int) bandsP->load();
    p.shape = (int) shapeP->load();
    p.harmonics = harmonicsP->load();
    p.tone = toneP->load();
    p.mix = mixP->load();
    p.outDb = outGainP->load();
    p.autoGain = autoGainP->load() > 0.5f;
    for (int k = 0; k < 3; ++k)
        p.crossover[k] = crossoverP[k]->load();
    for (int k = 0; k < kMaxBands; ++k)
    {
        p.drive[k] = driveP[k]->load();
        p.postDb[k] = postP[k]->load();
    }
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
    for (int k = 0; k < kMaxBands; ++k)
        meters.holdMax (kMeterBand1 + k, (float) gainToDb (res.bandPeak[k]));
}
} // namespace ofx::drive
