#include "NeuralAmpProcessor.h"

#include "NeuralAmpEditor.h"
#include "NeuralAmpIds.h"
#include "NeuralAmpPresets.h"
#include "NeuralAmpStrings.h"

#include <ofx/rig/KnobLaws.h>

#include <algorithm>
#include <cmath>

namespace ofx::neuralAmp
{
namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (core::makeBool (ids::gateOn, "Gate", false));
    layout.add (rig::makeThresholdKnob (ids::gateThreshold, "Gate Threshold", rig::gateThresholdDb (0.0f), rig::gateThresholdDb (10.0f)));
    layout.add (core::makeBool (ids::compOn, "Compressor", false));
    layout.add (rig::makeThresholdKnob (ids::compThreshold, "Comp Threshold", rig::compThresholdDb (0.0f), rig::compThresholdDb (10.0f)));
    layout.add (rig::makeDbKnob (ids::compLevel, "Comp Level"));
    layout.add (rig::makeUnitKnob (ids::gain, "Gain"));
    layout.add (core::makeBool (ids::eqOn, "EQ", true));
    layout.add (rig::makeDbKnob (ids::bass, "Bass"));
    layout.add (rig::makeDbKnob (ids::mid, "Mid"));
    layout.add (rig::makeDbKnob (ids::treble, "Treble"));
    layout.add (rig::makeDbKnob (ids::level, "Level"));
    layout.add (rig::makeUnitKnob (ids::reverb, "Reverb", 0.0f));
    layout.add (core::makeChoice (ids::reverbType, "Reverb Type", rig::GuitarReverb::typeNames(), 0));
    return layout;
}
} // namespace

juce::AudioProcessor::BusesProperties NeuralAmpProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

NeuralAmpProcessor::NeuralAmpProcessor()
    : core::OfxProcessor (makeBuses(), "NeuralAmp", makeLayout()),
      presets (apvts, "NeuralAmp", makeFactoryPresets())
{
    registerStrings();
    const auto value = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    values = { value (ids::gateOn),    value (ids::gateThreshold), value (ids::compOn), value (ids::compThreshold),
               value (ids::compLevel), value (ids::gain),          value (ids::eqOn),   value (ids::bass),
               value (ids::mid),       value (ids::treble),        value (ids::level),  value (ids::reverb),
               value (ids::reverbType) };
    nam.onChange = [this] { setLatencySamples (nam.getLatency()); };
}

NeuralAmpProcessor::~NeuralAmpProcessor() { nam.onChange = nullptr; }

juce::AudioProcessorEditor* NeuralAmpProcessor::createEditor() { return new NeuralAmpEditor (*this); }

void NeuralAmpProcessor::setNamFile (const juce::File& file)
{
    apvts.state.setProperty (kNamPathProperty, file.getFullPathName(), nullptr);
    nam.setFile (file);
    setLatencySamples (nam.getLatency());
}

void NeuralAmpProcessor::setIrFile (const juce::File& file)
{
    apvts.state.setProperty (kIrPathProperty, file.getFullPathName(), nullptr);
    ir.setFile (file);
}

void NeuralAmpProcessor::loadFilesFromState()
{
    const auto read = [this] (const char* property)
    {
        const auto path = apvts.state.getProperty (property).toString();
        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    };
    const auto model = read (kNamPathProperty), cabinet = read (kIrPathProperty);
    if (model != nam.getFile() || nam.getStatus() != rig::SlotStatus::Ready)
        nam.setFile (model);
    if (cabinet != ir.getFile() || ir.getStatus() != rig::SlotStatus::Ready)
        ir.setFile (cabinet);
}

void NeuralAmpProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    core::OfxProcessor::setStateInformation (data, sizeInBytes);
    loadFilesFromState();
    if (isNonRealtime())
        waitForFiles();
    setLatencySamples (nam.getLatency());
}

bool NeuralAmpProcessor::waitForFiles (int timeoutMs) const
{
    return nam.waitUntilLoaded (timeoutMs) && ir.waitUntilLoaded (timeoutMs);
}

void NeuralAmpProcessor::updateParameters() noexcept
{
    const bool eq = values.eqOn->load() > 0.5f;
    compressor.setParameters (values.compOn->load() > 0.5f, rig::compThresholdDb (values.compThreshold->load()),
                              rig::bipolarDb (values.compLevel->load()));
    gate.setParameters (values.gateOn->load() > 0.5f, rig::gateThresholdDb (values.gateThreshold->load()));
    gainSmoothed.setTarget (rig::bipolarGain (values.gain->load()));
    levelSmoothed.setTarget (rig::bipolarGain (values.level->load()));
    tone.setKnobs (eq ? values.bass->load() : rig::kKnobDefault, eq ? values.mid->load() : rig::kKnobDefault,
                   eq ? values.treble->load() : rig::kKnobDefault);
    reverb.setType ((rig::GuitarReverb::Type) juce::jlimit (0, 3, (int) std::lround (values.reverbType->load())));
    reverb.setAmount (values.reverb->load());
}

void NeuralAmpProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    nam.prepare (sampleRate, maxBlockSize);
    ir.prepare (sampleRate, maxBlockSize);
    tone.prepare (sampleRate);
    reverb.prepare (sampleRate, maxBlockSize);
    compressor.prepare (sampleRate);
    gate.prepare (sampleRate);
    gainSmoothed.prepare (sampleRate, 20.0);
    levelSmoothed.prepare (sampleRate, 20.0);
    gateGains.assign ((size_t) maxBlockSize, 1.0f);
    setLatencySamples (nam.getLatency());
    onHostReset();
}

void NeuralAmpProcessor::onHostReset() noexcept
{
    if (gateGains.empty())
        return;
    updateParameters();
    gainSmoothed.setCurrent (gainSmoothed.getTarget());
    levelSmoothed.setCurrent (levelSmoothed.getTarget());
    nam.reset();
    ir.reset();
    tone.reset();
    reverb.reset();
    compressor.reset();
    gate.reset();
}

void NeuralAmpProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int total = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || gateGains.empty())
        return;
    updateParameters();
    const bool mono = isMonoOn();
    gate.setDelay (nam.getLatency());

    for (int start = 0; start < total; start += (int) gateGains.size())
    {
        const int n = std::min ((int) gateGains.size(), total - start);
        float* l = buffer.getWritePointer (0) + start;
        float* r = buffer.getWritePointer (1) + start;

        for (int i = 0; i < n; ++i)
        {
            if (! std::isfinite (l[i]))
                l[i] = 0.0f;
            if (! std::isfinite (r[i]))
                r[i] = 0.0f;
        }
        meters.holdMax (kMeterInL, (float) dsp::gainToDb (buffer.getMagnitude (0, start, n)));
        meters.holdMax (kMeterInR, (float) dsp::gainToDb (buffer.getMagnitude (1, start, n)));

        float* right = mono ? nullptr : r; // mono: process the sum once, then copy
        if (mono)
            for (int i = 0; i < n; ++i)
                l[i] = 0.5f * (l[i] + r[i]);

        gate.analyse (l, right, gateGains.data(), n);
        compressor.process (l, right, n);
        for (int i = 0; i < n; ++i)
        {
            const float g = (float) gainSmoothed.next();
            l[i] *= g;
            if (right != nullptr)
                right[i] *= g;
        }
        nam.process (l, right, n);
        for (int i = 0; i < n; ++i)
        {
            l[i] *= gateGains[(size_t) i];
            if (right != nullptr)
                right[i] *= gateGains[(size_t) i];
        }
        tone.process (l, right, n);
        ir.process (l, right, n);
        reverb.process (l, right, n);

        bool finite = true;
        for (int i = 0; i < n; ++i)
        {
            const float g = (float) levelSmoothed.next();
            l[i] *= g;
            finite = finite && std::isfinite (l[i]);
            if (right != nullptr)
            {
                right[i] *= g;
                finite = finite && std::isfinite (right[i]);
            }
        }
        if (! finite)
        {
            onHostReset();
            std::fill (l, l + n, 0.0f);
            std::fill (r, r + n, 0.0f);
        }
        else
        {
            for (int i = 0; i < n; ++i)
                l[i] = rig::outputCeiling (l[i]);
            if (mono)
                std::copy (l, l + n, r);
            else
                for (int i = 0; i < n; ++i)
                    r[i] = rig::outputCeiling (r[i]);
        }

        meters.holdMax (kMeterOutL, (float) dsp::gainToDb (buffer.getMagnitude (0, start, n)));
        meters.holdMax (kMeterOutR, (float) dsp::gainToDb (buffer.getMagnitude (1, start, n)));
    }
}
} // namespace ofx::neuralAmp
