#pragma once

#include "VocoderIds.h"
#include "VocoderSynth.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>

#include <array>
#include <atomic>

namespace ofx::vocoder
{
class VocoderProcessor : public core::OfxProcessor
{
public:
    VocoderProcessor();

    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** MIDI input (audio thread, or any thread while no audio runs). Applied at the start of the next block. */
    void handleMidi (const juce::MidiBuffer& midi) noexcept;
    void noteOn (int note, float velocity) noexcept { synth.noteOn (note, velocity); }
    void noteOff (int note) noexcept { synth.noteOff (note); }

    /** Centre of analysis band b of n (0-based), in Hz. */
    static double bandCentreHz (int b, int n, double sampleRate) noexcept;
    /** Modulator level (dB) of analysis band b as of the end of the last block. */
    float getBandLevelDb (int b) const noexcept { return bandLevel[(size_t) b].load (std::memory_order_relaxed); }
    int getNumBands() const noexcept { return activeBands.load (std::memory_order_relaxed); }

protected:
    void processMidi (const juce::MidiBuffer& midi) noexcept override { handleMidi (midi); }
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void updateFilters (int bands, double formantSemitones);
    void updateEq();

    struct Band
    {
        dsp::Biquad an[2], syn[2];
        double modEnv = 0.0, carEnv = 0.0, peakHold = 0.0;
        float gL = 1.0f, gR = 1.0f;
    };

    std::atomic<float>* pBands = nullptr; std::atomic<float>* pFormant = nullptr; std::atomic<float>* pSmoothing = nullptr;
    std::atomic<float>* pRelease = nullptr; std::atomic<float>* pSpread = nullptr; std::atomic<float>* pWave = nullptr;
    std::atomic<float>* pTune = nullptr; std::atomic<float>* pDetune = nullptr; std::atomic<float>* pPulse = nullptr;
    std::atomic<float>* pSynthLevel = nullptr; std::atomic<float>* pScLevel = nullptr; std::atomic<float>* pNoiseMix = nullptr;
    std::atomic<float>* pNoiseFilter = nullptr; std::atomic<float>* pCarMix = nullptr; std::atomic<float>* pModMix = nullptr;
    std::atomic<float>* pVocMix = nullptr; std::atomic<float>* pSustain = nullptr; std::atomic<float>* pOutGain = nullptr;
    std::atomic<float>* pMute[3] = {}; std::atomic<float>* pSolo[3] = {};
    std::atomic<float>* pVoicePitch[kFixedVoices] = {};
    std::atomic<float>* pEqGain[kEqBands] = {}; std::atomic<float>* pEqFreq[kEqBands] = {}; std::atomic<float>* pEqQ[kEqBands] = {};

    double fs = 44100.0;
    int curBands = -1;
    float curFormant = 1000.0f;
    float eqCache[kEqBands * 3] = {};
    bool eqActive = false;
    std::array<Band, kMaxBands> band;
    std::array<dsp::Biquad, kEqBands> eq;
    dsp::Biquad noiseHp;
    CarrierSynth synth;
    uint32_t rng = 22222u;
    float gMod = 0, gCar = 0, gVoc = 0, gOut = 1;
    std::array<std::atomic<float>, kMaxBands> bandLevel {};
    std::atomic<int> activeBands { 20 };

    core::PresetManager presets;
};
} // namespace ofx::vocoder
