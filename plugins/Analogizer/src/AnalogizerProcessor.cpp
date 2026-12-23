#include "AnalogizerProcessor.h"

#include "AnalogizerEditor.h"
#include "AnalogizerIds.h"
#include "AnalogizerPresets.h"
#include "AnalogizerStrings.h"

namespace ofx::analogizer
{
using namespace core;

namespace
{
    TextFn unitText (int decimals, const char* unit)
    {
        return [decimals, u = juce::String (unit)] (float v, int) { return juce::String (v, decimals) + " " + u; };
    }
} // namespace

juce::AudioProcessor::BusesProperties AnalogizerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout AnalogizerProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    layout.add (makeBool (ids::active, "Active", true));
    layout.add (makeFloat (ids::intensity, "Intensity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, {}, 0, unitText (0, "%")));
    return layout;
}

AnalogizerProcessor::AnalogizerProcessor()
    : OfxProcessor (makeBuses(), "Analogizer", createLayout()),
      presets (apvts, "Analogizer", makeFactoryPresets())
{
    registerStrings();
    activeP = apvts.getRawParameterValue (ids::active);
    intensityP = apvts.getRawParameterValue (ids::intensity);
}

juce::AudioProcessorEditor* AnalogizerProcessor::createEditor()
{
    return new AnalogizerEditor (*this);
}

void AnalogizerProcessor::prepareDsp (double fs, int maxBlockSize)
{
    engine.prepare (fs, maxBlockSize);
    setLatencySamples (engine.getLatency());
}

void AnalogizerProcessor::onHostReset() noexcept
{
    engine.hostReset();
}

void AnalogizerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const bool active = activeP->load() > 0.5f;
    AnalogizerEngine::BlockResult res;
    engine.process (buffer, active, isMonoOn(), (double) intensityP->load(), res);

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
    if (active && res.changeValid)
    {
        meters.holdMax (kMeterLedL, res.changeDb[0]);
        meters.holdMax (kMeterLedR, res.changeDb[1]);
    }
}
} // namespace ofx::analogizer
