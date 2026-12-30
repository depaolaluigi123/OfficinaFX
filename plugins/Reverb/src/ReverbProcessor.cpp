#include "ReverbProcessor.h"

#include "ReverbCommon.h"
#include "ReverbEditor.h"
#include "ReverbIds.h"
#include "ReverbPresets.h"
#include "ReverbStrings.h"

#include <ofx/dsp/Math.h>
#include <ofx/dsp/TempoSync.h>

namespace ofx::reverb
{
using namespace core;

juce::AudioProcessor::BusesProperties ReverbProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ReverbProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto hz = [] (float v, int) { return formatFrequency (v); };
    const auto pct = util::unitText (0, "%");
    const auto db1 = util::unitText (1, "dB");

    layout.add (makeChoice (i::algorithm, "Algorithm",
                            { "Room", "Hall", "Chamber", "Plate", "Ambience", "Church", "Spring-like", "Reverse",
                              "Gated", "Non-linear", "Bloom", "Vintage Digital" },
                            kHall));
    layout.add (makeChoice (i::plateType, "Plate Type", { "Plate A", "Plate B", "Plate C", "Plate D" }, 1));
    layout.add (makeFloat (i::damper, "Damper", linearRange (0.0f, 100.0f, 1.0f), 20.0f, {}, 0, pct));
    layout.add (makeFloat (i::preDelay, "Pre-delay", juce::NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.4f), 20.0f, {},
                           1, ms, parseMilliseconds));
    layout.add (makeChoice (i::preDelaySync, "Pre-delay Sync", util::syncChoices(), 0));
    layout.add (makeFloat (i::size, "Size", linearRange (0.0f, 100.0f, 0.1f), 50.0f, {}, 0, pct));
    layout.add (makeFloat (i::decay, "Decay", logRange (0.1f, 30.0f), 2.0f, {}, 2, util::secondsText(), util::parseSeconds()));
    layout.add (makeFloat (i::buildup, "Build-up", juce::NormalisableRange<float> (0.0f, 1000.0f, 1.0f, 0.5f), 0.0f, {}, 0,
                           ms, parseMilliseconds));
    layout.add (makeFloat (i::diffusion, "Diffusion", linearRange (0.0f, 100.0f, 1.0f), 80.0f, {}, 0, pct));
    layout.add (makeFloat (i::density, "Density", linearRange (0.0f, 100.0f, 1.0f), 70.0f, {}, 0, pct));
    layout.add (makeFloat (i::earlyLevel, "Early Level", linearRange (-60.0f, 6.0f, 0.1f), -8.0f, {}, 1, util::dbOffText (-59.9f)));
    layout.add (makeFloat (i::tailLevel, "Tail Level", linearRange (-60.0f, 6.0f, 0.1f), 0.0f, {}, 1, util::dbOffText (-59.9f)));
    layout.add (makeChoice (i::erModel, "ER Model", { "Off", "Small room", "Large room", "Hall", "Studio", "Stage" },
                            kErLargeRoom));
    layout.add (makeFloat (i::distance, "Distance", linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pct));
    layout.add (makeFloat (i::roomSize, "Room Size", linearRange (0.0f, 100.0f, 1.0f), 50.0f, {}, 0, pct));
    layout.add (makeFloat (i::roomVariation, "Room Variation", linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pct));
    layout.add (makeFloat (i::erAbsorb, "ER Absorption", linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pct));
    layout.add (makeFloat (i::erLowCut, "ER Low Cut", logRange (20.0f, 1000.0f), 20.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::lowRatio, "Low Ratio", logRange (0.25f, 4.0f), 1.0f, {}, 2, util::ratioText(), util::parseRatio()));
    layout.add (makeFloat (i::lowFreq, "Low Freq", logRange (50.0f, 1000.0f), 250.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::highRatio, "High Ratio", logRange (0.25f, 4.0f), 1.0f, {}, 2, util::ratioText(), util::parseRatio()));
    layout.add (makeFloat (i::highFreq, "High Freq", logRange (1000.0f, 16000.0f), 4000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::modRate, "Mod Rate", logRange (0.05f, 5.0f), 0.6f, {}, 2, util::unitText (2, "Hz")));
    layout.add (makeFloat (i::modDepth, "Mod Depth", linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pct));
    layout.add (makeFloat (i::width, "Width", linearRange (0.0f, 200.0f, 1.0f), 100.0f, {}, 0, pct));
    layout.add (makeFloat (i::decorrelation, "Decorrelation", linearRange (0.0f, 100.0f, 1.0f), 30.0f, {}, 0, pct));
    layout.add (makeFloat (i::inLowCut, "Input Low Cut", logRange (20.0f, 1000.0f), 20.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::inHighCut, "Input High Cut", logRange (1000.0f, 20000.0f), 20000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::eqLsFreq, "EQ Low Shelf Freq", logRange (40.0f, 800.0f), 150.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::eqLsGain, "EQ Low Shelf Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::eqLbFreq, "EQ Low Bell Freq", logRange (60.0f, 2000.0f), 400.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::eqLbGain, "EQ Low Bell Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::eqLbQ, "EQ Low Bell Q", logRange (0.3f, 8.0f), 1.0f, {}, 2));
    layout.add (makeFloat (i::eqHbFreq, "EQ High Bell Freq", logRange (500.0f, 12000.0f), 3000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::eqHbGain, "EQ High Bell Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::eqHbQ, "EQ High Bell Q", logRange (0.3f, 8.0f), 1.0f, {}, 2));
    layout.add (makeFloat (i::eqHsFreq, "EQ High Shelf Freq", logRange (1000.0f, 16000.0f), 8000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::eqHsGain, "EQ High Shelf Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeChoice (i::dynMode, "Dynamics", { "Off", "Duck", "Expand" }, kDynOff));
    layout.add (makeFloat (i::dynThr, "Dynamics Threshold", linearRange (-60.0f, 0.0f, 0.1f), -30.0f, {}, 1, db1));
    layout.add (makeFloat (i::dynRange, "Dynamics Range", linearRange (0.0f, 40.0f, 0.1f), 12.0f, {}, 1, db1));
    layout.add (makeFloat (i::dynRecovery, "Dynamics Recovery", logRange (20.0f, 3000.0f), 300.0f, {}, 0, ms, parseMilliseconds));
    layout.add (makeBool (i::freeze, "Freeze", false));
    layout.add (makeFloat (i::drive, "Drive", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::wetDry, "Wet/Dry", linearRange (0.0f, 100.0f, 0.1f), 30.0f, {}, 0, pct));
    layout.add (makeFloat (i::dry, "Dry Level", linearRange (-60.0f, 6.0f, 0.1f), 0.0f, {}, 1, util::dbOffText (-59.9f)));
    layout.add (makeFloat (i::wet, "Wet Level", linearRange (-60.0f, 12.0f, 0.1f), 0.0f, {}, 1, util::dbOffText (-59.9f)));
    layout.add (makeBool (i::wetOnly, "Wet Only", false));
    return layout;
}

ReverbProcessor::ReverbProcessor()
    : OfxProcessor (makeBuses(), "Reverb", createLayout()),
      presets (apvts, "Reverb", makeFactoryPresets())
{
    registerStrings();
#define X(n) raw.n = apvts.getRawParameterValue (ids::n);
    OFX_RVB_PARAMS (X)
#undef X
    monoP = apvts.getRawParameterValue (suite_ids::mono);
}

juce::AudioProcessorEditor* ReverbProcessor::createEditor()
{
    return new ReverbEditor (*this);
}

void ReverbProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    engine.prepare (sampleRate, maxBlockSize);
}

void ReverbProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params ReverbProcessor::readParams (double bpm) const noexcept
{
    Params q;
    q.algorithm = (int) raw.algorithm->load();
    q.plateType = (int) raw.plateType->load();
    q.damper = raw.damper->load() * 0.01;
    {
        const int sync = (int) raw.preDelaySync->load();
        if (sync > 0)
            q.preDelayMs = std::min (500.0, util::syncBeats (sync) * 60000.0 / std::max (20.0, bpm));
        else
            q.preDelayMs = raw.preDelay->load();
    }
    q.size = raw.size->load() * 0.01;
    q.decay = raw.decay->load();
    q.buildupMs = raw.buildup->load();
    q.diffusion = raw.diffusion->load() * 0.01;
    q.density = raw.density->load() * 0.01;
    q.earlyDb = raw.earlyLevel->load();
    q.tailDb = raw.tailLevel->load();
    q.erModel = (int) raw.erModel->load();
    q.distance = raw.distance->load() * 0.01;
    q.roomSize = raw.roomSize->load() * 0.01;
    q.roomVariation = raw.roomVariation->load() * 0.01;
    q.erAbsorb = raw.erAbsorb->load() * 0.01;
    q.erLowCut = raw.erLowCut->load();
    q.lowRatio = raw.lowRatio->load();
    q.lowFreq = raw.lowFreq->load();
    q.highRatio = raw.highRatio->load();
    q.highFreq = raw.highFreq->load();
    q.modRate = raw.modRate->load();
    q.modDepth = raw.modDepth->load() * 0.01;
    q.width = raw.width->load() * 0.01;
    q.decorrelation = raw.decorrelation->load() * 0.01;
    q.inLowCut = raw.inLowCut->load();
    q.inHighCut = raw.inHighCut->load();
    q.lsFreq = raw.eqLsFreq->load();
    q.lsGain = raw.eqLsGain->load();
    q.lbFreq = raw.eqLbFreq->load();
    q.lbGain = raw.eqLbGain->load();
    q.lbQ = raw.eqLbQ->load();
    q.hbFreq = raw.eqHbFreq->load();
    q.hbGain = raw.eqHbGain->load();
    q.hbQ = raw.eqHbQ->load();
    q.hsFreq = raw.eqHsFreq->load();
    q.hsGain = raw.eqHsGain->load();
    q.dynMode = (int) raw.dynMode->load();
    q.dynThr = raw.dynThr->load();
    q.dynRange = raw.dynRange->load();
    q.dynRecoveryMs = raw.dynRecovery->load();
    q.freeze = raw.freeze->load() > 0.5f;
    q.drive = raw.drive->load() * 0.01;
    q.analog = raw.analog->load() * 0.01;
    q.wetDry = raw.wetDry->load() * 0.01;
    q.dryDb = raw.dry->load();
    q.wetDb = raw.wet->load();
    q.wetOnly = raw.wetOnly->load() > 0.5f;
    q.mono = monoP->load() > 0.5f;
    return q;
}

void ReverbProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const auto tempo = dsp::readHostTempo (getPlayHead());
    const Params q = readParams (tempo.bpm);

    BlockMeters m;
    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, q, m);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
    meters.holdMax (kMeterDyn, (float) m.dynReductionDb);
    meters.holdMax (kMeterTail, (float) gainToDb (m.tailPeak));
    meters.set (kMeterActive, m.shapeOpen ? 1.0f : 0.0f);
}
} // namespace ofx::reverb
