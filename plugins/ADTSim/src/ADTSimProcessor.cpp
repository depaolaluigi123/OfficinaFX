#include "ADTSimProcessor.h"

#include "ADTSimEditor.h"
#include "ADTSimIds.h"
#include "ADTSimPresets.h"
#include "ADTSimStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::adtsim
{
using namespace core;

juce::AudioProcessor::BusesProperties ADTSimProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ADTSimProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };

    layout.add (makeChoice (i::mode, "Mode", { "Voices", "Tape double" }, kVoices));

    static const bool defOn[kNumVoices] = { true, true, false, false };
    static const float defPan[kNumVoices] = { -60.0f, 60.0f, -25.0f, 25.0f };
    static const float defDelay[kNumVoices] = { 18.0f, 28.0f, 38.0f, 46.0f };
    static const float defDetune[kNumVoices] = { 7.0f, -8.0f, 4.0f, -5.0f };
    static const float defRate[kNumVoices] = { 0.30f, 0.37f, 0.45f, 0.52f };
    for (int k = 1; k <= kNumVoices; ++k)
    {
        const auto n = juce::String (k);
        const int j = k - 1;
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { i::on (k), 1 },
                                                                "Voice " + n + " On", defOn[j]));
        layout.add (makeFloat (i::gain (k).c_str(), ("Voice " + n + " Gain").toRawUTF8(),
                               linearRange (-24.0f, 6.0f, 0.1f), -3.0f, {}, 1, util::unitText (1, "dB")));
        layout.add (makeFloat (i::pan (k).c_str(), ("Voice " + n + " Pan").toRawUTF8(),
                               linearRange (-100.0f, 100.0f, 1.0f), defPan[j], {}, 0, util::unitText (0, "%")));
        layout.add (makeFloat (i::delay (k).c_str(), ("Voice " + n + " Delay").toRawUTF8(),
                               linearRange (0.0f, 60.0f, 0.01f), defDelay[j], {}, 1, ms, parseMilliseconds));
        layout.add (makeFloat (i::detune (k).c_str(), ("Voice " + n + " Detune").toRawUTF8(),
                               linearRange (-50.0f, 50.0f, 0.1f), defDetune[j], {}, 1, util::unitText (1, "ct")));
        layout.add (makeFloat (i::depth (k).c_str(), ("Voice " + n + " Depth").toRawUTF8(),
                               linearRange (0.0f, 100.0f, 1.0f), 25.0f, {}, 0, util::unitText (0, "%")));
        layout.add (makeFloat (i::rate (k).c_str(), ("Voice " + n + " Rate").toRawUTF8(), logRange (0.05f, 10.0f),
                               defRate[j], {}, 2, util::unitText (2, "Hz")));
        layout.add (makeFloat (i::feedback (k).c_str(), ("Voice " + n + " Feedback").toRawUTF8(),
                               linearRange (0.0f, 70.0f, 1.0f), 0.0f, {}, 0, util::unitText (0, "%")));
        layout.add (makeChoice (i::octave (k).c_str(), ("Voice " + n + " Octave").toRawUTF8(),
                                { "-1 oct", "0 oct", "+1 oct" }, kOctaveSame));
    }

    layout.add (makeBool (i::direct, "Direct", true));
    layout.add (makeFloat (i::directGain, "Direct Gain", linearRange (-24.0f, 6.0f, 0.1f), 0.0f, {}, 1,
                           util::unitText (1, "dB")));
    layout.add (makeFloat (i::directPan, "Direct Pan", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeFloat (i::eqLow, "EQ Low", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::unitText (1, "dB")));
    layout.add (makeFloat (i::eqHigh, "EQ High", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, {}, 1,
                           util::unitText (1, "dB")));
    layout.add (makeBool (i::alignDirect, "Align Direct", false));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::unitText (1, "dB")));

    layout.add (makeFloat (i::adtTime, "Copy Delay", logRange (1.0f, 40.0f), 18.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeFloat (i::varispeed, "Speed Offset", linearRange (-20.0f, 20.0f, 0.1f), 0.0f, {}, 1,
                           util::unitText (1, "%")));
    layout.add (makeChoice (i::position, "Position", { "Behind", "In front" }, kBehind));
    layout.add (makeBool (i::lfoOn, "LFO On", false));
    layout.add (makeFloat (i::lfoRate, "LFO Rate", logRange (0.05f, 10.0f), 0.4f, {}, 2, util::unitText (2, "Hz")));
    layout.add (makeChoice (i::lfoSync, "LFO Sync", util::syncChoices(), 0));
    layout.add (makeChoice (i::lfoShape, "LFO Shape", { "Sine", "Triangle", "Smooth random", "Sample & hold" }, kShapeSine));
    layout.add (makeFloat (i::lfoRange, "LFO Excursion", linearRange (0.0f, 5.0f, 0.01f), 1.0f, {}, 2,
                           util::unitText (2, "ms")));
    layout.add (makeFloat (i::flutter, "Flutter", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::flutterRate, "Flutter Rate", logRange (3.0f, 20.0f), 9.0f, {}, 1, util::unitText (1, "Hz")));
    layout.add (makeFloat (i::srcPan, "Original Pan", linearRange (-100.0f, 100.0f, 1.0f), -25.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeFloat (i::srcDrive, "Original Drive", linearRange (0.0f, 24.0f, 0.1f), 0.0f, {}, 1,
                           util::unitText (1, "dB")));
    layout.add (makeBool (i::srcMute, "Original Mute", false));
    layout.add (makeBool (i::srcPhase, "Original Phase", false));
    layout.add (makeFloat (i::srcLevel, "Original Level", linearRange (-24.0f, 6.0f, 0.1f), 0.0f, {}, 1,
                           util::unitText (1, "dB")));
    layout.add (makeFloat (i::cpyPan, "Copy Pan", linearRange (-100.0f, 100.0f, 1.0f), 25.0f, {}, 0,
                           util::unitText (0, "%")));
    layout.add (makeFloat (i::cpyDrive, "Copy Drive", linearRange (0.0f, 24.0f, 0.1f), 0.0f, {}, 1,
                           util::unitText (1, "dB")));
    layout.add (makeBool (i::cpyMute, "Copy Mute", false));
    layout.add (makeBool (i::cpyPhase, "Copy Phase", false));
    layout.add (makeFloat (i::cpyLevel, "Copy Level", linearRange (-24.0f, 6.0f, 0.1f), -2.0f, {}, 1,
                           util::unitText (1, "dB")));
    return layout;
}

ADTSimProcessor::ADTSimProcessor()
    : OfxProcessor (makeBuses(), "ADTSim", createLayout()),
      presets (apvts, "ADTSim", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const std::string& id) { return apvts.getRawParameterValue (id.c_str()); };
    for (int k = 1; k <= kNumVoices; ++k)
        voices[k - 1] = { get (i::on (k)),    get (i::gain (k)),   get (i::pan (k)),
                          get (i::delay (k)), get (i::detune (k)), get (i::depth (k)),
                          get (i::rate (k)),  get (i::feedback (k)), get (i::octave (k)) };
    modeP = get (i::mode);
    directP = get (i::direct);
    directGainP = get (i::directGain);
    directPanP = get (i::directPan);
    eqLowP = get (i::eqLow);
    eqHighP = get (i::eqHigh);
    alignP = get (i::alignDirect);
    outGainP = get (i::outGain);
    adtTimeP = get (i::adtTime);
    varispeedP = get (i::varispeed);
    positionP = get (i::position);
    lfoOnP = get (i::lfoOn);
    lfoRateP = get (i::lfoRate);
    lfoSyncP = get (i::lfoSync);
    lfoShapeP = get (i::lfoShape);
    lfoRangeP = get (i::lfoRange);
    flutterP = get (i::flutter);
    flutterRateP = get (i::flutterRate);
    srcPanP = get (i::srcPan);
    srcDriveP = get (i::srcDrive);
    srcMuteP = get (i::srcMute);
    srcPhaseP = get (i::srcPhase);
    srcLevelP = get (i::srcLevel);
    cpyPanP = get (i::cpyPan);
    cpyDriveP = get (i::cpyDrive);
    cpyMuteP = get (i::cpyMute);
    cpyPhaseP = get (i::cpyPhase);
    cpyLevelP = get (i::cpyLevel);
    monoP = get (i::mono);

    apvts.addParameterListener (ids::mode, this);
    apvts.addParameterListener (ids::position, this);
}

ADTSimProcessor::~ADTSimProcessor()
{
    apvts.removeParameterListener (ids::mode, this);
    apvts.removeParameterListener (ids::position, this);
}

juce::AudioProcessorEditor* ADTSimProcessor::createEditor()
{
    return new ADTSimEditor (*this);
}

int ADTSimProcessor::computeLatency() const noexcept
{
    return Engine::latencyFor ((int) modeP->load(), (int) positionP->load(), currentSampleRate);
}

void ADTSimProcessor::parameterChanged (const juce::String&, float)
{
    setLatencySamples (computeLatency());
}

void ADTSimProcessor::prepareDsp (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (computeLatency());
}

void ADTSimProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params ADTSimProcessor::readParams() const noexcept
{
    Params p;
    p.mode = (int) modeP->load();
    for (int k = 0; k < kNumVoices; ++k)
    {
        auto& v = p.voices[(size_t) k];
        const auto& r = voices[k];
        v.on = r.on->load() > 0.5f;
        v.gain = dsp::dbToGain (r.gain->load());
        v.pan = r.pan->load() * 0.01;
        v.delayMs = r.delay->load();
        v.detuneCents = r.detune->load();
        v.depth = r.depth->load() * 0.01;
        v.rate = r.rate->load();
        v.feedback = r.feedback->load() * 0.01;
        v.octave = (int) r.octave->load();
    }
    p.directOn = directP->load() > 0.5f;
    p.directGain = dsp::dbToGain (directGainP->load());
    p.directPan = directPanP->load() * 0.01;
    p.eqLowDb = eqLowP->load();
    p.eqHighDb = eqHighP->load();
    p.alignDirect = alignP->load() > 0.5f;
    p.outGain = dsp::dbToGain (outGainP->load());
    p.adtTimeMs = adtTimeP->load();
    p.varispeed = varispeedP->load() * 0.01;
    p.position = (int) positionP->load();
    p.lfoOn = lfoOnP->load() > 0.5f;
    p.lfoRate = lfoRateP->load();
    p.lfoSync = (int) lfoSyncP->load();
    p.lfoShape = (int) lfoShapeP->load();
    p.lfoRangeMs = lfoRangeP->load();
    p.flutter = flutterP->load() * 0.01;
    p.flutterRate = flutterRateP->load();
    p.src = { srcPanP->load() * 0.01, srcDriveP->load(), srcMuteP->load() > 0.5f, srcPhaseP->load() > 0.5f,
              dsp::dbToGain (srcLevelP->load()) };
    p.cpy = { cpyPanP->load() * 0.01, cpyDriveP->load(), cpyMuteP->load() > 0.5f, cpyPhaseP->load() > 0.5f,
              dsp::dbToGain (cpyLevelP->load()) };
    p.mono = monoP->load() > 0.5f;
    return p;
}

void ADTSimProcessor::processDsp (juce::AudioBuffer<float>& buffer)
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
} // namespace ofx::adtsim