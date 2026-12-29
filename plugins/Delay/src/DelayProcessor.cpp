#include "DelayProcessor.h"

#include "DelayEditor.h"
#include "DelayIds.h"
#include "DelayPresets.h"
#include "DelayStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::delay
{
using namespace core;

juce::AudioProcessor::BusesProperties DelayProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout DelayProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto hz = [] (float v, int) { return formatFrequency (v); };

    layout.add (makeChoice (i::engine, "Engine", { "Single", "Ping-pong", "Multi-tap", "Multiband", "Tape Echo", "Drum Echo", "Diffuse", "Oil Can" }, kSingle));
    layout.add (makeFloat (i::time, "Time", logRange (1.0f, 4000.0f), 350.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeChoice (i::sync, "Sync", util::syncChoices(), 0));
    layout.add (makeFloat (i::feedback, "Feedback", linearRange (0.0f, 110.0f, 0.1f), 35.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 30.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::unitText (1, "dB")));
    layout.add (makeFloat (i::hiPass, "High-pass", logRange (20.0f, 2000.0f), 20.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::loPass, "Low-pass", logRange (200.0f, 20000.0f), 20000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeChoice (i::character, "Character", { "Digital", "Analog Drive", "Tape Tone", "LoFi", "Analog BBD" }, kDigital));
    layout.add (makeFloat (i::modRate, "Mod Rate", logRange (0.05f, 10.0f), 0.5f, {}, 2, util::unitText (2, "Hz")));
    layout.add (makeFloat (i::modDepth, "Mod Depth", linearRange (0.0f, 10.0f, 0.01f), 2.0f, {}, 2, util::unitText (2, "ms")));
    layout.add (makeBool (i::modOn, "Modulation", false));
    layout.add (makeBool (i::modMono, "Mono Modulation", false));
    layout.add (makeFloat (i::width, "Width", linearRange (0.0f, 200.0f, 1.0f), 100.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeBool (i::phaseL, "Phase L", false));
    layout.add (makeBool (i::phaseR, "Phase R", false));
    layout.add (makeBool (i::freeze, "Freeze", false));
    layout.add (makeFloat (i::duck, "Duck", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeFloat (i::duckRelease, "Duck Release", logRange (20.0f, 2000.0f), 300.0f, {}, 0, ms,
                           parseMilliseconds));
    layout.add (makeFloat (i::offset, "Offset", logRange (0.25f, 4.0f), 1.0f, {}, 2, util::unitText (2, "x")));
    layout.add (makeBool (i::snap, "Snap", false));
    layout.add (makeBool (i::reverse, "Reverse", false));

    for (int k = 1; k <= kNumHeads; ++k)
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { i::headOn (k), 1 },
                                                                "Head " + juce::String (k), true));
    layout.add (makeChoice (i::drumRecord, "Record Head", { "Short", "Long" }, kRecordShort));
    static constexpr float headVolume[kNumHeads] = { 100.0f, 80.0f, 65.0f, 50.0f }; // softer and softer, like repeats
    for (int k = 1; k <= kNumHeads; ++k)
    {
        const auto n = juce::String (k);
        layout.add (makeFloat (i::headLevel (k).c_str(), ("Head " + n + " Volume").toRawUTF8(),
                               linearRange (0.0f, 100.0f, 1.0f), headVolume[k - 1], {}, 0, util::unitText (0, "%")));
        layout.add (makeFloat (i::headPan (k).c_str(), ("Head " + n + " Pan").toRawUTF8(),
                               linearRange (-100.0f, 100.0f, 1.0f), (k % 2 == 1) ? -50.0f : 50.0f, {}, 0, util::unitText (0, "%")));
    }

    layout.add (makeFloat (i::diffusion, "Diffusion", linearRange (0.0f, 100.0f, 1.0f), 60.0f, {}, 0, util::unitText (0, "%")));

    const juce::StringArray filters { "Off", "LP", "HP", "BP" };
    static const float defaultTimes[kNumTaps] = { 125.0f, 250.0f, 375.0f, 500.0f, 625.0f, 750.0f };
    for (int k = 1; k <= kNumTaps; ++k)
    {
        const auto n = juce::String (k);
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { i::tapOn (k), 1 }, "Tap " + n + " On",
                                                                k <= 4));
        layout.add (makeFloat (i::tapTime (k).c_str(), ("Tap " + n + " Time").toRawUTF8(), logRange (1.0f, 4000.0f),
                               defaultTimes[k - 1], {}, 1, ms, parseMilliseconds));
        layout.add (makeChoice (i::tapSync (k).c_str(), ("Tap " + n + " Sync").toRawUTF8(), util::syncChoices(), 0));
        layout.add (makeFloat (i::tapGain (k).c_str(), ("Tap " + n + " Gain").toRawUTF8(),
                               linearRange (-60.0f, 0.0f, 0.1f), -3.0f * (float) (k - 1), {}, 1, util::unitText (1, "dB")));
        layout.add (makeFloat (i::tapPan (k).c_str(), ("Tap " + n + " Pan").toRawUTF8(),
                               linearRange (-100.0f, 100.0f, 1.0f), (k % 2 == 1) ? -40.0f : 40.0f, {}, 0, util::unitText (0, "%")));
        layout.add (makeChoice (i::tapFilter (k).c_str(), ("Tap " + n + " Filter").toRawUTF8(), filters, 0));
        layout.add (makeFloat (i::tapFreq (k).c_str(), ("Tap " + n + " Freq").toRawUTF8(), logRange (20.0f, 20000.0f),
                               2000.0f, {}, 0, hz, parseFrequency));
    }
    layout.add (makeFloat (i::fbTapTime, "FB Tap Time", logRange (1.0f, 4000.0f), 500.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeChoice (i::fbTapSync, "FB Tap Sync", util::syncChoices(), 0));
    layout.add (makeFloat (i::fbTapGain, "FB Tap Gain", linearRange (-60.0f, 0.0f, 0.1f), -60.0f, {}, 1, util::unitText (1, "dB")));
    layout.add (makeFloat (i::fbTapPan, "FB Tap Pan", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, {}, 0, util::unitText (0, "%")));
    layout.add (makeChoice (i::fbTapFilter, "FB Tap Filter", filters, 0));
    layout.add (makeFloat (i::fbTapFreq, "FB Tap Freq", logRange (20.0f, 20000.0f), 2000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeChoice (i::fbSource, "FB Source",
                            { "Tap 1", "Tap 2", "Tap 3", "Tap 4", "Tap 5", "Tap 6", "Feedback tap" }, 6));

    layout.add (makeFloat (i::split1, "Split 1", logRange (50.0f, 5000.0f), 200.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::split2, "Split 2", logRange (200.0f, 18000.0f), 2000.0f, {}, 0, hz, parseFrequency));
    static const float bandTimes[kNumBands] = { 375.0f, 250.0f, 125.0f };
    for (int k = 1; k <= kNumBands; ++k)
    {
        const auto n = juce::String (k);
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { i::bandMute (k), 1 },
                                                                "Band " + n + " Mute", false));
        layout.add (makeFloat (i::bandTime (k).c_str(), ("Band " + n + " Time").toRawUTF8(), logRange (1.0f, 4000.0f),
                               bandTimes[k - 1], {}, 1, ms, parseMilliseconds));
        layout.add (makeChoice (i::bandSync (k).c_str(), ("Band " + n + " Sync").toRawUTF8(), util::syncChoices(), 0));
        layout.add (makeFloat (i::bandFeedback (k).c_str(), ("Band " + n + " Feedback").toRawUTF8(),
                               linearRange (0.0f, 110.0f, 0.1f), 30.0f, {}, 0, util::unitText (0, "%")));
        layout.add (makeFloat (i::bandGain (k).c_str(), ("Band " + n + " Gain").toRawUTF8(),
                               linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::unitText (1, "dB")));
        layout.add (makeFloat (i::bandCross (k).c_str(), ("Band " + n + " Cross").toRawUTF8(),
                               linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, util::unitText (0, "%")));
        layout.add (makeFloat (i::bandModRate (k).c_str(), ("Band " + n + " Mod Rate").toRawUTF8(),
                               logRange (0.05f, 10.0f), 0.5f, {}, 2, util::unitText (2, "Hz")));
        layout.add (makeFloat (i::bandModDepth (k).c_str(), ("Band " + n + " Mod Depth").toRawUTF8(),
                               linearRange (0.0f, 10.0f, 0.01f), 0.0f, {}, 2, util::unitText (2, "ms")));
    }
    return layout;
}

DelayProcessor::DelayProcessor()
    : OfxProcessor (makeBuses(), "Delay", createLayout()),
      presets (apvts, "Delay", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const std::string& id) { return apvts.getRawParameterValue (id.c_str()); };
    engineP = get (i::engine);
    timeP = get (i::time);
    syncP = get (i::sync);
    feedbackP = get (i::feedback);
    mixP = get (i::mix);
    outGainP = get (i::outGain);
    hiPassP = get (i::hiPass);
    loPassP = get (i::loPass);
    characterP = get (i::character);
    modRateP = get (i::modRate);
    modDepthP = get (i::modDepth);
    modOnP = get (i::modOn);
    modMonoP = get (i::modMono);
    drumRecordP = get (i::drumRecord);
    widthP = get (i::width);
    phaseLP = get (i::phaseL);
    phaseRP = get (i::phaseR);
    freezeP = get (i::freeze);
    duckP = get (i::duck);
    duckReleaseP = get (i::duckRelease);
    offsetP = get (i::offset);
    snapP = get (i::snap);
    reverseP = get (i::reverse);
    diffusionP = get (i::diffusion);
    split1P = get (i::split1);
    split2P = get (i::split2);
    fbSourceP = get (i::fbSource);
    monoP = get (i::mono);
    for (int k = 1; k <= kNumHeads; ++k)
    {
        headP[(size_t) (k - 1)] = get (i::headOn (k));
        headLevelP[(size_t) (k - 1)] = get (i::headLevel (k));
        headPanP[(size_t) (k - 1)] = get (i::headPan (k));
    }
    for (int k = 1; k <= kNumTaps; ++k)
        taps[k - 1] = { get (i::tapOn (k)),   get (i::tapTime (k)),   get (i::tapSync (k)), get (i::tapGain (k)),
                        get (i::tapPan (k)), get (i::tapFilter (k)), get (i::tapFreq (k)) };
    taps[kNumTaps] = { nullptr,           get (i::fbTapTime),   get (i::fbTapSync), get (i::fbTapGain),
                       get (i::fbTapPan), get (i::fbTapFilter), get (i::fbTapFreq) };
    for (int k = 1; k <= kNumBands; ++k)
        bands[k - 1] = { get (i::bandMute (k)),     get (i::bandTime (k)),    get (i::bandSync (k)),
                         get (i::bandFeedback (k)), get (i::bandGain (k)),    get (i::bandCross (k)),
                         get (i::bandModRate (k)),  get (i::bandModDepth (k)) };
}

juce::AudioProcessorEditor* DelayProcessor::createEditor()
{
    return new DelayEditor (*this);
}

void DelayProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void DelayProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params DelayProcessor::readParams() const noexcept
{
    Params p;
    p.engine = (int) engineP->load();
    p.timeMs = timeP->load();
    p.sync = (int) syncP->load();
    p.feedback = feedbackP->load() * 0.01;
    p.mix = mixP->load() * 0.01;
    p.outGain = dsp::dbToGain (outGainP->load());
    p.hiPass = hiPassP->load();
    p.loPass = loPassP->load();
    p.character = (int) characterP->load();
    p.modRate = modRateP->load();
    p.modDepthMs = modDepthP->load();
    p.modOn = modOnP->load() > 0.5f;
    p.modMono = modMonoP->load() > 0.5f;
    p.recordHead = (int) drumRecordP->load();
    p.width = widthP->load() * 0.01;
    p.phaseL = phaseLP->load() > 0.5f;
    p.phaseR = phaseRP->load() > 0.5f;
    p.freeze = freezeP->load() > 0.5f;
    p.duck = duckP->load() * 0.01;
    p.duckReleaseMs = duckReleaseP->load();
    p.offset = offsetP->load();
    p.snap = snapP->load() > 0.5f;
    p.reverse = reverseP->load() > 0.5f;
    p.diffusion = diffusionP->load() * 0.01;
    p.fbSource = (int) fbSourceP->load();
    p.split1 = split1P->load();
    p.split2 = split2P->load();
    p.mono = monoP->load() > 0.5f;
    for (size_t k = 0; k < headP.size(); ++k)
    {
        p.heads[k] = headP[k]->load() > 0.5f;
        p.headLevel[k] = headLevelP[k]->load() * 0.01;
        p.headPan[k] = headPanP[k]->load() * 0.01;
    }

    for (int k = 0; k <= kNumTaps; ++k)
    {
        auto& dst = k < kNumTaps ? p.taps[(size_t) k] : p.fbTap;
        const auto& src = taps[k];
        dst.on = src.on != nullptr ? src.on->load() > 0.5f : true;
        dst.timeMs = src.time->load();
        dst.sync = (int) src.sync->load();
        const double gainDb = src.gain->load();
        dst.gain = gainDb <= -59.9 ? 0.0 : dsp::dbToGain (gainDb);
        dst.pan = src.pan->load() * 0.01;
        dst.filter = (int) src.filter->load();
        dst.freq = src.freq->load();
    }
    for (int k = 0; k < kNumBands; ++k)
    {
        auto& dst = p.bands[(size_t) k];
        const auto& src = bands[k];
        dst.mute = src.mute->load() > 0.5f;
        dst.timeMs = src.time->load();
        dst.sync = (int) src.sync->load();
        dst.feedback = src.feedback->load() * 0.01;
        dst.gain = dsp::dbToGain (src.gain->load());
        dst.cross = src.cross->load() * 0.01;
        dst.modRate = src.modRate->load();
        dst.modDepthMs = src.modDepth->load();
    }
    return p;
}

void DelayProcessor::processDsp (juce::AudioBuffer<float>& buffer)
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
    meters.holdMax (kMeterDuck, (float) m.duckReduction);
}
} // namespace ofx::delay
