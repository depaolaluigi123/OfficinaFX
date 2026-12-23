#include "PluginTemplateProcessor.h"

#include "PluginTemplateEditor.h"
#include "PluginTemplateIds.h"
#include "PluginTemplatePresets.h"
#include "PluginTemplateStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::pluginTemplate
{
using namespace core;

juce::AudioProcessor::BusesProperties PluginTemplateProcessor::makeBuses()
{
    // Stereo in/out. For a sidechain add: .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PluginTemplateProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    // The suite-wide "mono" and "bypass" parameters are appended by OfxProcessor: do not add them here.
    layout.add (makeFloat (ids::gain, "Gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeChoice (ids::mode, "Mode", { "Clean", "Soft" }, kClean));
    return layout;
}

PluginTemplateProcessor::PluginTemplateProcessor()
    : OfxProcessor (makeBuses(), "PluginTemplate", createLayout()),
      presets (apvts, "PluginTemplate", makeFactoryPresets())
{
    registerStrings(); // the plugin registers its own strings: no shared table to edit
    gainParam = apvts.getRawParameterValue (ids::gain);
    modeParam = apvts.getRawParameterValue (ids::mode);
}

juce::AudioProcessorEditor* PluginTemplateProcessor::createEditor()
{
    return new PluginTemplateEditor (*this);
}

void PluginTemplateProcessor::prepareDsp (double sampleRate, int)
{
    smoothedGain.reset (sampleRate, 0.02);
    smoothedGain.setCurrentAndTargetValue ((float) dsp::dbToGain (gainParam->load()));
    // If the effect adds latency: call setLatencySamples (n) here. Bypass compensates it automatically.
}

void PluginTemplateProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    // No allocation, locks or I/O in here: this runs on the audio thread.
    const int n = buffer.getNumSamples();
    const int channels = juce::jmin (2, buffer.getNumChannels());
    smoothedGain.setTargetValue ((float) dsp::dbToGain (gainParam->load()));
    const bool soft = (int) modeParam->load() == kSoft;

    const bool mono = isMonoOn(); // suite-wide "Mono" switch: every plugin must honour it
    float peak[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        const float g = smoothedGain.getNextValue();
        float v[2] = { 0.0f, 0.0f };
        for (int c = 0; c < channels; ++c)
        {
            float x = buffer.getReadPointer (c)[i];
            if (! std::isfinite (x)) // never let NaN/Inf from the host propagate
                x = 0.0f;
            x *= g;
            v[c] = soft ? std::tanh (x) : x;
        }
        if (mono && channels == 2)
            v[0] = v[1] = 0.5f * (v[0] + v[1]);
        for (int c = 0; c < channels; ++c)
        {
            buffer.getWritePointer (c)[i] = v[c];
            peak[c] = juce::jmax (peak[c], std::abs (v[c]));
        }
    }
    // Publish meter values for the editor (dB; the editor reads them with MeterSource::take()).
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::pluginTemplate