#include "TapeSimProcessor.h"

#include "TapeSimEditor.h"
#include "TapeSimIds.h"
#include "TapeSimPresets.h"
#include "TapeSimStrings.h"

#include <ofx/dsp/TempoSync.h>

namespace ofx::tapesim
{
using namespace core;

namespace
{
    TextFn unitText (int decimals, const char* unit)
    {
        return [decimals, u = juce::String (unit)] (float v, int) { return juce::String (v, decimals) + " " + u; };
    }
    const juce::StringArray kSyncItems { "Free", "1/16", "1/8", "1/8T", "1/8D", "1/4", "1/4D", "1/2", "1/1" };
} // namespace

juce::AudioProcessor::BusesProperties TapeSimProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout TapeSimProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto db = unitText (1, "dB");
    const auto pc = unitText (0, "%");
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto hz = [] (float v, int) { return formatFrequency (v); };

    layout.add (makeChoice (i::machine, "Machine", { "Reel 2-track", "Reel multitrack", "Cassette" }, kReel2));
    layout.add (makeChoice (i::speed, "Speed", { "1.875 ips", "7.5 ips", "15 ips", "30 ips" }, kIps15));
    layout.add (makeChoice (i::tapeType, "Tape Type", { "Low output", "Standard", "High output" }, kStandard));
    layout.add (makeFloat (i::inputLevel, "Input Level", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, {}, 1, db));
    layout.add (makeFloat (i::outputLevel, "Output Level", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, {}, 1, db));
    layout.add (makeBool (i::linkIO, "Gain Compensation", false));
    layout.add (makeFloat (i::bias, "Bias", linearRange (-50.0f, 50.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::saturation, "Saturation", linearRange (0.0f, 100.0f, 1.0f), 50.0f, {}, 0, pc));
    layout.add (makeFloat (i::headroom, "Headroom", linearRange (0.0f, 24.0f, 0.1f), 12.0f, {}, 1, db));
    layout.add (makeChoice (i::preEmphasis, "Pre-emphasis", { "NAB", "IEC" }, kNab));
    layout.add (makeFloat (i::headBump, "Head Bump", linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pc));
    layout.add (makeFloat (i::hiss, "Hiss", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::asperity, "Asperity", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::crosstalk, "Crosstalk", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::wowDepth, "Wow Depth", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::wowRate, "Wow Rate", logRange (0.1f, 3.0f), 0.8f, {}, 2, unitText (2, "Hz")));
    layout.add (makeFloat (i::flutterDepth, "Flutter Depth", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pc));
    layout.add (makeFloat (i::flutterRate, "Flutter Rate", logRange (3.0f, 20.0f), 9.0f, {}, 1, unitText (1, "Hz")));
    layout.add (makeFloat (i::motorQuality, "Speed Stability", linearRange (0.0f, 100.0f, 1.0f), 100.0f, {}, 0, pc));
    layout.add (makeFloat (i::headQuality, "Head Condition", linearRange (0.0f, 100.0f, 1.0f), 100.0f, {}, 0, pc));
    layout.add (makeFloat (i::tapeQuality, "Tape Condition", linearRange (0.0f, 100.0f, 1.0f), 100.0f, {}, 0, pc));
    layout.add (makeBool (i::outClip, "Output Clip", false));

    layout.add (makeChoice (i::delayMode, "Delay Mode", { "Off", "Slap", "Feedback", "Multi-head" }, kDelayOff));
    layout.add (makeFloat (i::delayTimeL, "Delay Time L", logRange (1.0f, 2000.0f), 180.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeFloat (i::delayTimeR, "Delay Time R", logRange (1.0f, 2000.0f), 270.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeChoice (i::delaySync, "Delay Sync", kSyncItems, 0));
    layout.add (makeFloat (i::delayFeedback, "Delay Feedback", linearRange (0.0f, 95.0f, 1.0f), 35.0f, {}, 0, pc));
    layout.add (makeFloat (i::delayHP, "Delay High-pass", logRange (20.0f, 2000.0f), 100.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::delayLP, "Delay Low-pass", logRange (500.0f, 20000.0f), 5000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::delayWet, "Delay Wet", linearRange (0.0f, 100.0f, 1.0f), 50.0f, {}, 0, pc));

    static const float defLevel[kNumHeads] = { 0.0f, -4.0f, -8.0f, -12.0f };
    static const float defPan[kNumHeads] = { -60.0f, 60.0f, -30.0f, 30.0f };
    for (int k = 1; k <= kNumHeads; ++k)
    {
        const auto n = juce::String (k);
        layout.add (makeFloat (i::headLevel (k).c_str(), ("Head " + n + " Level").toRawUTF8(), linearRange (-60.0f, 0.0f, 0.1f),
                               defLevel[k - 1], {}, 1, db));
        layout.add (makeFloat (i::headPan (k).c_str(), ("Head " + n + " Pan").toRawUTF8(), linearRange (-100.0f, 100.0f, 1.0f),
                               defPan[k - 1], {}, 0, pc));
        layout.add (makeFloat (i::headDistance (k).c_str(), ("Head " + n + " Distance").toRawUTF8(), logRange (0.25f, 4.0f),
                               (float) k, {}, 2, unitText (2, "x")));
    }
    return layout;
}

TapeSimProcessor::TapeSimProcessor()
    : OfxProcessor (makeBuses(), "TapeSim", createLayout()),
      presets (apvts, "TapeSim", makeFactoryPresets())
{
    registerStrings();
    namespace i = ids;
    auto get = [this] (const std::string& id) { return apvts.getRawParameterValue (id.c_str()); };
    raw.machine = get (i::machine);
    raw.speed = get (i::speed);
    raw.tapeType = get (i::tapeType);
    raw.inputLevel = get (i::inputLevel);
    raw.outputLevel = get (i::outputLevel);
    raw.linkIO = get (i::linkIO);
    raw.bias = get (i::bias);
    raw.saturation = get (i::saturation);
    raw.headroom = get (i::headroom);
    raw.preEmphasis = get (i::preEmphasis);
    raw.headBump = get (i::headBump);
    raw.hiss = get (i::hiss);
    raw.asperity = get (i::asperity);
    raw.crosstalk = get (i::crosstalk);
    raw.wowDepth = get (i::wowDepth);
    raw.wowRate = get (i::wowRate);
    raw.flutterDepth = get (i::flutterDepth);
    raw.flutterRate = get (i::flutterRate);
    raw.motorQuality = get (i::motorQuality);
    raw.headQuality = get (i::headQuality);
    raw.tapeQuality = get (i::tapeQuality);
    raw.outClip = get (i::outClip);
    raw.delayMode = get (i::delayMode);
    raw.delayTimeL = get (i::delayTimeL);
    raw.delayTimeR = get (i::delayTimeR);
    raw.delaySync = get (i::delaySync);
    raw.delayFeedback = get (i::delayFeedback);
    raw.delayHP = get (i::delayHP);
    raw.delayLP = get (i::delayLP);
    raw.delayWet = get (i::delayWet);
    for (int k = 0; k < kNumHeads; ++k)
    {
        raw.headLevel[k] = get (i::headLevel (k + 1));
        raw.headPan[k] = get (i::headPan (k + 1));
        raw.headDistance[k] = get (i::headDistance (k + 1));
    }
}

juce::AudioProcessorEditor* TapeSimProcessor::createEditor()
{
    return new TapeSimEditor (*this);
}

void TapeSimProcessor::prepareDsp (double fs, int maxBlockSize)
{
    engine.prepare (fs, maxBlockSize);
    setLatencySamples (engine.getLatency());
}

Params TapeSimProcessor::readParams() const noexcept
{
    Params p;
    p.machine = (int) raw.machine->load();
    p.speed = (int) raw.speed->load();
    p.tapeType = (int) raw.tapeType->load();
    p.preEmphasis = (int) raw.preEmphasis->load();
    p.inputDb = raw.inputLevel->load();
    p.outputDb = raw.outputLevel->load();
    p.linkIO = raw.linkIO->load() > 0.5f;
    p.outClip = raw.outClip->load() > 0.5f;
    p.bias = raw.bias->load();
    p.saturation = raw.saturation->load();
    p.headroom = raw.headroom->load();
    p.headBump = raw.headBump->load();
    p.hiss = raw.hiss->load();
    p.asperity = raw.asperity->load();
    p.crosstalk = raw.crosstalk->load();
    p.wowDepth = raw.wowDepth->load();
    p.wowRate = raw.wowRate->load();
    p.flutterDepth = raw.flutterDepth->load();
    p.flutterRate = raw.flutterRate->load();
    p.motorQ = raw.motorQuality->load();
    p.headQ = raw.headQuality->load();
    p.tapeQ = raw.tapeQuality->load();
    p.delayMode = (int) raw.delayMode->load();
    p.delayTimeL = raw.delayTimeL->load();
    p.delayTimeR = raw.delayTimeR->load();
    p.delaySync = (int) raw.delaySync->load();
    p.delayFeedback = raw.delayFeedback->load();
    p.delayHP = raw.delayHP->load();
    p.delayLP = raw.delayLP->load();
    p.delayWet = raw.delayWet->load();
    for (int k = 0; k < kNumHeads; ++k)
    {
        p.headLevelDb[k] = raw.headLevel[k]->load();
        p.headPan[k] = raw.headPan[k]->load();
        p.headDistance[k] = raw.headDistance[k]->load();
    }
    p.mono = isMonoOn();
    return p;
}

void TapeSimProcessor::onHostReset() noexcept
{
    engine.reset();
}

void TapeSimProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    Params p = readParams();
    p.bpm = dsp::readHostTempo (getPlayHead()).bpm;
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
    meters.holdMax (kMeterFlux, res.fluxDb);
}
} // namespace ofx::tapesim
