// Officina Neural Amp - processor: compressor, gain, neural model, gate, EQ, impulse response, reverb, level. GPLv3.
#pragma once

#include "NeuralAmpDynamics.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/rig/GuitarReverb.h>
#include <ofx/rig/IrSlot.h>
#include <ofx/rig/NamSlot.h>
#include <ofx/rig/ToneStack.h>

#include <vector>

namespace ofx::neuralAmp
{
class NeuralAmpProcessor : public core::OfxProcessor
{
public:
    NeuralAmpProcessor();
    ~NeuralAmpProcessor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 6.0; }

    void setStateInformation (const void* data, int sizeInBytes) override;

    /** An empty File removes the file. Stored in the state. */
    void setNamFile (const juce::File& file);
    void setIrFile (const juce::File& file);
    juce::File getNamFile() const { return nam.getFile(); }
    juce::File getIrFile() const { return ir.getFile(); }
    rig::SlotStatus getNamStatus() const { return nam.getStatus(); }
    rig::SlotStatus getIrStatus() const { return ir.getStatus(); }
    /** Waits for background loading (tests, offline rendering). */
    bool waitForFiles (int timeoutMs = 10000) const;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;
    void onHostReset() noexcept override;

private:
    static BusesProperties makeBuses();
    void updateParameters() noexcept;
    void loadFilesFromState();

    core::PresetManager presets;
    rig::NamSlot nam;
    rig::IrSlot ir;
    rig::ToneStack tone;
    rig::GuitarReverb reverb;
    Compressor compressor;
    NoiseGate gate;
    dsp::SmoothedParam gainSmoothed, levelSmoothed;
    std::vector<float> gateGains;

    struct Values
    {
        std::atomic<float>*gateOn, *gateThreshold, *compOn, *compThreshold, *compLevel, *gain, *eqOn, *bass, *mid, *treble,
            *level, *reverb, *reverbType;
    } values {};
};
} // namespace ofx::neuralAmp
