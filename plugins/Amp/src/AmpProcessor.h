#pragma once

#include "AmpCabinet.h"
#include "AmpDsp.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Oversampler.h>
#include <ofx/dsp/PitchDetector.h>

#include <atomic>
#include <memory>
#include <vector>

namespace ofx::amp
{
/** Guitar and bass amplifier: gate, compressor, wah, pedal (Boost / Overdrive / Fuzz), a four-channel head (pre-amp stages,
    passive tone network, power stage with supply sag, presence, output transformer) and a cabinet (four built-in ones with a
    microphone, or an impulse response file). The input is always the mono sum, the output is the same signal on both channels.

    The pedal and the head run oversampled (2x / 4x / 8x, polyphase IIR). The total latency is fixed: the longest oversampler
    latency plus the 64 samples of the cabinet, whatever the quality, the channel or the cabinet are. Controls change on a grid
    of 32 samples counted from the start of the stream, so the result does not depend on the block size. Changing channel,
    pedal, cabinet or quality fades the output out, switches while it is silent, lets the new settings run silently for 8 ms and fades it in. */
class AmpProcessor : public core::OfxProcessor
{
public:
    AmpProcessor();
    ~AmpProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.3; }
    core::PresetManager& getPresets() noexcept override { return presets; }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- cabinet impulse response (message thread)
    /** Chooses the file, selects the cabinet "File" and loads it in the background. An empty file clears it. */
    void loadImpulseResponse (const juce::File& file);
    juce::File getImpulseResponseFile() const;
    int getIrStatus() const noexcept { return irStatus.load(); }
    /** Waits until the background load of the impulse response has finished. False on timeout. */
    bool waitForIrLoad (int timeoutMs = 10000) const;

    // ---- readings for the editor and the tests
    struct TunerReading
    {
        float hz = 0.0f, clarity = 0.0f;
        bool voiced = false;
    };
    TunerReading getTunerReading() const noexcept { return { tunerHz.load(), tunerClarity.load(), tunerVoiced.load() }; }
    /** Wah position 0..1 last set by MIDI control change 11 or 4, or -1 if none was received yet. */
    float getMidiWahPosition() const noexcept { return midiWah.load(); }
    /** Position of the wah sweep (0..1) as used by the filter now. */
    float getWahPosition() const noexcept { return wahShown.load(); }

    /** Total latency of the quality index (valid after prepareToPlay): always the same value. */
    int getLatencyBreakdownOversampler() const noexcept { return osLatencyMax; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;
    void processMidi (const juce::MidiBuffer& midi) noexcept override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    class IrLoader;
    void requestIrLoad();
    void readParams() noexcept;
    void controlTick() noexcept;
    bool switchPending() const noexcept;
    void applySwitch() noexcept;
    void resetAll() noexcept;
    void processChunk (float* left, float* right, int len) noexcept;
    int effectiveCabinet() const noexcept;
    static double osRateFor (double fs, int quality) noexcept { return fs * (double) (2 << quality); }

    // parameters
    struct Raw
    {
        std::atomic<float> *input = nullptr, *gateOn = nullptr, *gateThreshold = nullptr, *compOn = nullptr, *compAmount = nullptr,
                           *wahMode = nullptr, *wahPosition = nullptr, *wahSens = nullptr, *pedal = nullptr, *pedalDrive = nullptr,
                           *pedalTone = nullptr, *pedalLevel = nullptr, *channel = nullptr, *gain = nullptr, *bass = nullptr,
                           *mid = nullptr, *treble = nullptr, *presence = nullptr, *master = nullptr, *sag = nullptr,
                           *bright = nullptr, *cabinet = nullptr, *micPosition = nullptr, *micDistance = nullptr,
                           *quality = nullptr, *tunerOn = nullptr, *output = nullptr;
    } raw {};

    // configuration
    double fs = 44100.0;
    int maxBlock = 0;
    dsp::Oversampler os[kNumQualities];
    int osLatency[kNumQualities] = {}, osLatencyMax = 0, totalLatency = 0;
    double fadeStep = 0.1;

    // blocks
    Gate gate;
    Compressor comp;
    Wah wah;
    Pedals pedals;
    Head head;
    PowerOutput power;
    Cabinet cab;
    dsp::PitchDetector pitch;

    // switching state
    int curChannel = kCrunch, curPedal = kPedalOff, curCab = kCabClosed4x12, curQuality = kQuality4x;
    int tgtChannel = kCrunch, tgtPedal = kPedalOff, tgtCab = kCabClosed4x12, tgtQuality = kQuality4x;
    int fadePhase = 0; // 0 idle, 1 fading out, 3 silent while the new settings warm up, 2 fading in
    int holdTicks = 0, holdTicksMax = 1;
    bool freshStart = true; // true until the first control tick after prepareToPlay
    double fadeStart = 1.0, fadeEnd = 1.0;
    double padLine[32] = {};
    int padPos = 0, padLen = 0;

    // smoothed controls (grid rate)
    Smooth sIn, sOut, sGateThr, sCompAmt, sCompMix, sWahPos, sWahMix, sPedDrive, sPedTone, sPedLevel, sGain, sBass, sMid, sTreble,
        sPresence, sMaster, sSag, sMicPos, sMicDist, sTuner;
    double inStart = 1.0, inEnd = 1.0, outStart = 1.0, outEnd = 1.0;
    bool gateEngaged = false, compOn = false, tunerActive = false, brightOn = false, wahOn = false;
    int wahModeNow = kWahOff;
    double wahSens01 = 0.5, wahBase01 = 0.5;
    int gridPos = 0;

    // chunk work areas
    float pre[kGrid] = {};
    float cabIn[kGrid] = {};
    float cabOut[kGrid] = {};
    double load[kGrid] = {};

    // meters and readings
    double peakIn = 0.0, peakOut = 0.0;
    std::atomic<float> tunerHz { 0.0f }, tunerClarity { 0.0f }, midiWah { -1.0f }, wahShown { 0.5f };
    std::atomic<bool> tunerVoiced { false };
    bool badState = false;

    // impulse response
    mutable juce::CriticalSection irLock; ///< protects irPath and irSerial
    juce::CriticalSection cabLock;        ///< protects the cabinet (prepare against the loader's submit)
    juce::String irPath;
    int irSerial = 0;
    std::atomic<int> irStatus { kIrNone };
    std::atomic<double> hostRate { 0.0 };
    std::unique_ptr<IrLoader> loader;

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmpProcessor)
};
} // namespace ofx::amp
