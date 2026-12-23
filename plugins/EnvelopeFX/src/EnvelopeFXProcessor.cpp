#include "EnvelopeFXProcessor.h"

#include "EnvelopeFXEditor.h"
#include "EnvelopeFXIds.h"
#include "EnvelopeFXPresets.h"
#include "EnvelopeFXStrings.h"

namespace ofx::envelopefx
{
using namespace core;

juce::AudioProcessor::BusesProperties EnvelopeFXProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout EnvelopeFXProcessor::createLayout()
{
    namespace i = ids;
    using util::unitText;
    APVTS::ParameterLayout layout;
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto hz = [] (float v, int) { return formatFrequency (v); };
    const auto pct = [] (const char* id, const char* name, float lo, float hi, float def)
    { return makeFloat (id, name, linearRange (lo, hi, 0.1f), def, {}, 0, unitText (0, "%")); };

    layout.add (makeFloat (i::envLength, "Envelope Length", logRange (10.0f, 4000.0f), 300.0f, {}, 0, ms, parseMilliseconds));
    layout.add (makeChoice (i::sync, "Sync", util::syncChoices(), 0));
    layout.add (pct (i::sensitivity, "Sensitivity", 0.0f, 100.0f, 50.0f));
    layout.add (pct (i::volumeRange, "Volume Range", -100.0f, 100.0f, -50.0f));
    layout.add (pct (i::lowCutRange, "Low Cut Range", 0.0f, 100.0f, 0.0f));
    layout.add (pct (i::lowCutRes, "Low Cut Resonance", 0.0f, 100.0f, 20.0f));
    layout.add (pct (i::highCutRange, "High Cut Range", 0.0f, 100.0f, 0.0f));
    layout.add (pct (i::highCutRes, "High Cut Resonance", 0.0f, 100.0f, 20.0f));
    layout.add (pct (i::glitchRange, "Glitch Range", 0.0f, 100.0f, 0.0f));
    layout.add (pct (i::delayRange, "Delay Range", 0.0f, 100.0f, 0.0f));
    layout.add (makeFloat (i::delayTimeFactor, "Delay Time Factor", logRange (0.0625f, 1.0f), 0.25f, {}, 2,
                           [] (float v, int) { return "x " + juce::String (v, 2); }));
    layout.add (pct (i::delayFeedback, "Delay Feedback", 0.0f, 95.0f, 40.0f));
    layout.add (makeFloat (i::delayLowCut, "Delay Low Cut", logRange (20.0f, 2000.0f), 100.0f, {}, 0, hz, parseFrequency));
    layout.add (pct (i::delayLowRes, "Delay Low Cut Resonance", 0.0f, 100.0f, 0.0f));
    layout.add (makeFloat (i::delayHighCut, "Delay High Cut", logRange (500.0f, 20000.0f), 8000.0f, {}, 0, hz, parseFrequency));
    layout.add (pct (i::delayHighRes, "Delay High Cut Resonance", 0.0f, 100.0f, 0.0f));
    layout.add (pct (i::mix, "Mix", 0.0f, 100.0f, 100.0f));
    return layout;
}

EnvelopeFXProcessor::EnvelopeFXProcessor()
    : OfxProcessor (makeBuses(), "EnvelopeFX", createLayout()),
      presets (apvts, "EnvelopeFX", makeFactoryPresets())
{
    registerStrings();
    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    lengthP = get (i::envLength);
    syncP = get (i::sync);
    sensP = get (i::sensitivity);
    volP = get (i::volumeRange);
    lowP = get (i::lowCutRange);
    lowResP = get (i::lowCutRes);
    highP = get (i::highCutRange);
    highResP = get (i::highCutRes);
    glitchP = get (i::glitchRange);
    delayAmtP = get (i::delayRange);
    delayFactorP = get (i::delayTimeFactor);
    delayFbP = get (i::delayFeedback);
    dLowP = get (i::delayLowCut);
    dLowResP = get (i::delayLowRes);
    dHighP = get (i::delayHighCut);
    dHighResP = get (i::delayHighRes);
    mixP = get (i::mix);
}

juce::AudioProcessorEditor* EnvelopeFXProcessor::createEditor()
{
    return new EnvelopeFXEditor (*this);
}

void EnvelopeFXProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void EnvelopeFXProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params EnvelopeFXProcessor::readParams() const noexcept
{
    Params p;
    p.envLengthMs = lengthP->load();
    p.sync = (int) syncP->load();
    p.sensitivity = sensP->load() * 0.01;
    p.volume = volP->load() * 0.01;
    p.lowCut = lowP->load() * 0.01;
    p.lowCutRes = lowResP->load() * 0.01;
    p.highCut = highP->load() * 0.01;
    p.highCutRes = highResP->load() * 0.01;
    p.glitch = glitchP->load() * 0.01;
    p.delayAmount = delayAmtP->load() * 0.01;
    p.delayFactor = delayFactorP->load();
    p.delayFeedback = delayFbP->load() * 0.01;
    p.delayLowCut = dLowP->load();
    p.delayLowRes = dLowResP->load() * 0.01;
    p.delayHighCut = dHighP->load();
    p.delayHighRes = dHighResP->load() * 0.01;
    p.mix = mixP->load() * 0.01;
    p.mono = isMonoOn();
    return p;
}

void EnvelopeFXProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    const Params p = readParams();
    const auto tempo = dsp::readHostTempo (getPlayHead());
    BlockMeters m;
    engine.process (p, tempo, buffer.getWritePointer (0), buffer.getWritePointer (1), n, m);
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (m.outPeak[1]));
}
} // namespace ofx::envelopefx
