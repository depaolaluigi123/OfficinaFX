#include "ClickReducerProcessor.h"

#include "ClickReducerEditor.h"
#include "ClickReducerIds.h"
#include "ClickReducerPresets.h"
#include "ClickReducerStrings.h"

namespace ofx::clickreducer
{
using namespace core;

juce::AudioProcessor::BusesProperties ClickReducerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ClickReducerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeBool (ids::master, "Master", true));
    l.add (makeBool (ids::popOn, "Pop Removal", false));
    l.add (makeFloat (ids::popThr, "Pop Threshold", linearRange (-50.0f, 50.0f, 0.5f), 18.0f, "dB", 1));
    l.add (makeFloat (ids::popSens, "Pop Sensitivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeBool (ids::clickOn, "Click Removal", true));
    l.add (makeFloat (ids::clickThr, "Click Threshold", linearRange (-50.0f, 50.0f, 0.5f), 20.0f, "dB", 1));
    l.add (makeFloat (ids::clickSens, "Click Sensitivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeBool (ids::crackleOn, "Crackle Removal", false));
    l.add (makeFloat (ids::crackleThr, "Crackle Threshold", linearRange (-50.0f, 50.0f, 0.5f), 14.0f, "dB", 1));
    l.add (makeFloat (ids::crackleSens, "Crackle Sensitivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::shape, "Click shape tolerance", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::reduction, "Crackle reduction", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeBool (ids::dialogue, "Speech Mode", false));
    l.add (makeFloat (ids::voiceThr, "Voice Protection", linearRange (10.0f, 95.0f, 1.0f), 60.0f, "%", 0));
    l.add (makeFloat (ids::lowFreq, "Detection low frequency", logRange (20.0f, 2000.0f), 20.0f, "Hz", 0));
    l.add (makeFloat (ids::highFreq, "Detection high frequency", logRange (2000.0f, 20000.0f), 20000.0f, "Hz", 0));
    l.add (makeChoice (ids::monitor, "Monitor", { "Output", "Removed only" }, 0));
    l.add (makeBool (ids::popDouble, "Pop Double Pass", false));
    l.add (makeBool (ids::clickDouble, "Click Double Pass", false));
    l.add (makeBool (ids::crackleDouble, "Crackle Double Pass", false));
    return l;
}

ClickReducerProcessor::ClickReducerProcessor()
    : OfxProcessor (makeBuses(), "ClickReducer", createLayout()),
      presets (apvts, "ClickReducer", makeFactoryPresets())
{
    registerStrings();
    const char* order[20] = { ids::master, ids::popOn, ids::popThr, ids::popSens, ids::clickOn, ids::clickThr,
                              ids::clickSens, ids::crackleOn, ids::crackleThr, ids::crackleSens, ids::shape,
                              ids::reduction, ids::dialogue, ids::voiceThr, ids::lowFreq, ids::highFreq,
                              ids::monitor, ids::popDouble, ids::clickDouble, ids::crackleDouble };
    for (int i = 0; i < 20; ++i)
        p[i] = apvts.getRawParameterValue (order[i]);
}

juce::AudioProcessorEditor* ClickReducerProcessor::createEditor()
{
    return new ClickReducerEditor (*this);
}

EngineParams ClickReducerProcessor::readParams() const
{
    EngineParams e;
    e.master = p[0]->load() > 0.5f;
    e.popOn = p[1]->load() > 0.5f;
    e.popThrDb = p[2]->load();
    e.popSens = p[3]->load() * 0.01f;
    e.clickOn = p[4]->load() > 0.5f;
    e.clickThrDb = p[5]->load();
    e.clickSens = p[6]->load() * 0.01f;
    e.crackleOn = p[7]->load() > 0.5f;
    e.crackleThrDb = p[8]->load();
    e.crackleSens = p[9]->load() * 0.01f;
    e.shape = p[10]->load() * 0.01f;
    e.reduction = p[11]->load() * 0.01f;
    e.dialogue = p[12]->load() > 0.5f;
    e.voiceThr = p[13]->load() * 0.01f;
    e.lowFreq = p[14]->load();
    e.highFreq = p[15]->load();
    e.removedOnly = (int) p[16]->load() == 1;
    return e;
}

void ClickReducerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // States saved before the double-pass switches existed do not carry them: they must load as off, also when the
    // instance had them on before.
    for (auto* id : { ids::popDouble, ids::clickDouble, ids::crackleDouble })
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (0.0f);
    OfxProcessor::setStateInformation (data, sizeInBytes);
}

// Next graph column of channel c with both stages merged: the first stage gives input, levels, thresholds; the
// second one (40 ms later in real time, same time axis) the output; counts and removed peaks add up.
bool ClickReducerProcessor::takeMerged (int c, Column& a) noexcept
{
    Column b;
    if (! channels2[c].takeColumn (b) || ! channels[c].takeColumn (a))
        return false;
    a.outMin = b.outMin;
    a.outMax = b.outMax;
    a.removed += b.removed;
    auto add = [] (std::uint16_t x, std::uint16_t y) { return (std::uint16_t) std::min (65535, (int) x + (int) y); };
    a.popCount = add (a.popCount, b.popCount);
    a.clickCount = add (a.clickCount, b.clickCount);
    a.crackleCount = add (a.crackleCount, b.crackleCount);
    return true;
}

void ClickReducerProcessor::publishColumns (bool both)
{
    Column a, b;
    while (takeMerged (0, a))
    {
        if (both && takeMerged (1, b))
        {
            a.inMin = std::min (a.inMin, b.inMin);
            a.inMax = std::max (a.inMax, b.inMax);
            a.outMin = std::min (a.outMin, b.outMin);
            a.outMax = std::max (a.outMax, b.outMax);
            a.removed = std::max (a.removed, b.removed);
            a.popLevel = std::max (a.popLevel, b.popLevel);
            a.clickLevel = std::max (a.clickLevel, b.clickLevel);
            a.popCount = std::max (a.popCount, b.popCount);
            a.clickCount = std::max (a.clickCount, b.clickCount);
            a.crackleCount = std::max (a.crackleCount, b.crackleCount);
            a.boost = std::max (a.boost, b.boost);
            a.popThr = std::max (a.popThr, b.popThr);
            a.clickThr = std::max (a.clickThr, b.clickThr);
            a.crackleThr = std::max (a.crackleThr, b.crackleThr);
        }
        if (columns.isReaderActive())
            columns.push (a);
    }
    if (! both)
        while (takeMerged (1, b))
        {
        }
}

void ClickReducerProcessor::prepareDsp (double sampleRate, int)
{
    for (auto& c : channels)
        c.prepare (sampleRate);
    for (auto& c : channels2)
        c.prepare (sampleRate);
    delaySamples = 2 * channels[0].getLatency();
    int r = 1;
    while (r < delaySamples + 2)
        r <<= 1;
    delayMask = r - 1;
    delayPos = 0;
    for (auto& d : inDelay)
        d.assign ((size_t) r, 0.0f);
    setLatencySamples (delaySamples);
}

void ClickReducerProcessor::onHostReset() noexcept
{
    // Channel::reset only fills buffers (no allocation): audio history, detectors, trackers, pending columns
    for (auto& c : channels)
        c.reset();
    for (auto& c : channels2)
        c.reset();
    for (auto& d : inDelay)
        std::fill (d.begin(), d.end(), 0.0f);
    delayPos = 0;
}

void ClickReducerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    auto prm = readParams();
    const bool removedMonitor = prm.removedOnly;
    prm.removedOnly = false; // the monitor is made here: delayed input minus the final output
    auto prm2 = prm;         // second stage: only the sections that are on and doubled
    prm2.popOn = prm.popOn && p[17]->load() > 0.5f;
    prm2.clickOn = prm.clickOn && p[18]->load() > 0.5f;
    prm2.crackleOn = prm.crackleOn && p[19]->load() > 0.5f;
    const bool mono = isMonoOn() && nch == 2;
    float peak[2] = { 0.0f, 0.0f }, remPeak = 0.0f;
    const int startPos = delayPos;
    for (int c = 0; c < nch; ++c)
    {
        auto* d = buffer.getWritePointer (c);
        const float* r = nch > 1 ? buffer.getReadPointer (1) : nullptr;
        int pos = startPos;
        const int cc = mono ? 0 : c;
        if (mono && c == 1)
            juce::FloatVectorOperations::copy (d, buffer.getReadPointer (0), n);
        else
            for (int i = 0; i < n; ++i)
            {
                const float x = mono ? 0.5f * (d[i] + r[i]) : d[i]; // r is set whenever mono
                auto& dl = inDelay[cc];
                dl[(size_t) (pos & delayMask)] = std::isfinite (x) ? x : 0.0f;
                const float din = dl[(size_t) ((pos - delaySamples) & delayMask)];
                ++pos;
                float y = channels2[cc].process (channels[cc].process (x, prm), prm2);
                if (! std::isfinite (y))
                    y = 0.0f;
                y = juce::jlimit (-16.0f, 16.0f, y);
                remPeak = juce::jmax (remPeak, std::abs (din - y));
                d[i] = removedMonitor ? din - y : y;
            }
        for (int i = 0; i < n; ++i)
            peak[c] = juce::jmax (peak[c], std::abs (d[i]));
    }
    delayPos = (startPos + n) & delayMask;
    meters.holdMax (kMeterOut, (float) dsp::gainToDb (juce::jmax (peak[0], peak[1])));
    meters.holdMax (kMeterRemoved, (float) dsp::gainToDb (remPeak));
    publishColumns (nch > 1 && ! mono);
}
} // namespace ofx::clickreducer
