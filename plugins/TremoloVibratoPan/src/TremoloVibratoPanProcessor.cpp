#include "TremoloVibratoPanProcessor.h"

#include "TremoloVibratoPanEditor.h"
#include "TremoloVibratoPanIds.h"
#include "TremoloVibratoPanPresets.h"
#include "TremoloVibratoPanStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::tremolovibratopan
{
using namespace core;

juce::AudioProcessor::BusesProperties TremoloVibratoPanProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout TremoloVibratoPanProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;

    layout.add (makeFloat (i::rate, "Rate", logRange (0.05f, 30.0f), 4.0f, {}, 2, util::unitText (2, "Hz")));
    layout.add (makeChoice (i::sync, "Sync", util::syncChoices(), 0));
    layout.add (makeChoice (i::waveform, "Waveform",
                            { "Sine", "Triangle", "Square", "Saw up", "Sample & hold", "Smooth random" }, kSine));

    layout.add (makeBool (i::amOn, "AM On", true));
    layout.add (makeFloat (i::amDepth, "Tremolo Depth", linearRange (0.0f, 100.0f, 0.1f), 50.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::amPhase, "Tremolo Phase", linearRange (0.0f, 360.0f, 1.0f), 0.0f, {}, 0, util::unitText (0, "deg")));

    layout.add (makeBool (i::fmOn, "FM On", false));
    layout.add (makeFloat (i::fmDepth, "Vibrato Depth", linearRange (0.0f, 400.0f, 0.1f), 30.0f, {}, 0, util::unitText (0, "cents")));
    layout.add (makeFloat (i::fmPhase, "Vibrato Phase", linearRange (0.0f, 360.0f, 1.0f), 0.0f, {}, 0, util::unitText (0, "deg")));

    layout.add (makeBool (i::panOn, "Pan On", false));
    layout.add (makeFloat (i::panRange, "Pan Width", linearRange (0.0f, 100.0f, 0.1f), 50.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::panCenter, "Pan Offset", linearRange (-100.0f, 100.0f, 0.1f), 0.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::xFactor, "Pan rate x", logRange (0.25f, 4.0f), 1.0f, {}, 2, util::unitText (2, "x")));

    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::gain, "Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::unitText (1, "dB")));
    return layout;
}

TremoloVibratoPanProcessor::TremoloVibratoPanProcessor()
    : OfxProcessor (makeBuses(), "TremoloVibratoPan", createLayout()),
      presets (apvts, "TremoloVibratoPan", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    rateP = get (i::rate);
    syncP = get (i::sync);
    waveP = get (i::waveform);
    amOnP = get (i::amOn);
    amDepthP = get (i::amDepth);
    amPhaseP = get (i::amPhase);
    fmOnP = get (i::fmOn);
    fmDepthP = get (i::fmDepth);
    fmPhaseP = get (i::fmPhase);
    panOnP = get (i::panOn);
    panRangeP = get (i::panRange);
    panCenterP = get (i::panCenter);
    xFactorP = get (i::xFactor);
    mixP = get (i::mix);
    gainP = get (i::gain);
    monoP = get (i::mono);

    apvts.addParameterListener (ids::fmOn, this);
}

TremoloVibratoPanProcessor::~TremoloVibratoPanProcessor()
{
    apvts.removeParameterListener (ids::fmOn, this);
}

juce::AudioProcessorEditor* TremoloVibratoPanProcessor::createEditor()
{
    return new TremoloVibratoPanEditor (*this);
}

int TremoloVibratoPanProcessor::computeLatency() const noexcept
{
    return fmOnP->load() > 0.5f ? Engine::fmLatencySamples (currentSampleRate) : 0;
}

void TremoloVibratoPanProcessor::parameterChanged (const juce::String&, float)
{
    setLatencySamples (computeLatency());
}

void TremoloVibratoPanProcessor::prepareDsp (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (computeLatency());
}

Params TremoloVibratoPanProcessor::readParams() const noexcept
{
    Params p;
    p.rate = rateP->load();
    p.sync = (int) syncP->load();
    p.waveform = (int) waveP->load();
    p.amOn = amOnP->load() > 0.5f;
    p.amDepth = amDepthP->load() * 0.01;
    p.amPhase = amPhaseP->load() / 360.0;
    p.fmOn = fmOnP->load() > 0.5f;
    p.fmCents = fmDepthP->load();
    p.fmPhase = fmPhaseP->load() / 360.0;
    p.panOn = panOnP->load() > 0.5f;
    p.panRange = panRangeP->load() * 0.01;
    p.panCenter = panCenterP->load() * 0.01;
    p.xFactor = xFactorP->load();
    p.mix = mixP->load() * 0.01;
    p.gain = dsp::dbToGain (gainP->load());
    p.mono = monoP->load() > 0.5f;
    return p;
}

void TremoloVibratoPanProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const Params p = readParams();
    const auto tempo = dsp::readHostTempo (getPlayHead());
    BlockMeters m;
    engine.process (p, tempo, buffer.getWritePointer (0), buffer.getWritePointer (1), n, m);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
}
} // namespace ofx::tremolovibratopan
