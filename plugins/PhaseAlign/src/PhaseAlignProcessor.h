#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>

#include <array>
#include <atomic>
#include <vector>

namespace ofx::phasealign
{
/** Result of a capture analysis. lagSamples > 0: B arrives later than A (delay A by that much to align). */
struct CaptureResult
{
    bool valid = false;
    int lagSamples = 0;
    double lagMs = 0.0;
    double correlation = 0.0; ///< normalised cross-correlation at the best lag, signed
    bool inverted = false;    ///< best correlation is negative: flip one polarity
    std::vector<float> overlayA, overlayB, overlayBAligned; ///< decimated waveform excerpt for the GUI
};

class PhaseAlignProcessor : public core::OfxProcessor
{
public:
    PhaseAlignProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** True once 2 s of A and B have been recorded since the `capture` parameter was switched on. */
    bool isCaptureReady() const noexcept { return captureReady.load (std::memory_order_acquire); }
    bool isCaptureRecording() const noexcept { return captureParam->load() > 0.5f && ! isCaptureReady(); }
    /** Cross-correlation over the recorded 2 s (message thread; allocates). */
    CaptureResult computeCapture();
    double getSampleRateHz() const noexcept { return sampleRateHz.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    struct Delay
    {
        std::vector<float> buf;
        int mask = 0, pos = 0;
        void prepare (int maxSamples);
        void clear();
        float process (float x, int d) noexcept
        {
            buf[(size_t) pos] = x;
            const float y = buf[(size_t) ((pos - d) & mask)];
            pos = (pos + 1) & mask;
            return y;
        }
    };
    struct Allpass1
    {
        double a = 0.0, z = 0.0;
        void set (double sr, double f) noexcept;
        double process (double x) noexcept
        {
            const double y = a * x + z;
            z = x - a * y;
            return y;
        }
        void reset() noexcept { z = 0.0; }
    };
    struct Section // one allpass section of one lane
    {
        Allpass1 p1, p2;
        dsp::Biquad bq;
        void reset() noexcept { p1.reset(); p2.reset(); bq.reset(); }
    };
    struct PathParams
    {
        std::atomic<float>*flip, *gain, *delay, *type[2], *freq[2], *q[2];
    };
    struct SectionCache
    {
        int type = -1;
        float f = -1.0f, q = -1.0f;
    };

    void setSection (Section& s, int type, double f, double q) const noexcept;
    void captureWrite (const float* a, const float* b, int n) noexcept;

    std::array<PathParams, 2> path {};
    std::atomic<float> *modeParam, *monitorParam, *captureParam, *xoverParam, *linkParam, *soloTopsParam, *soloSubsParam;
    std::atomic<float> *subPhase[2], *subDelay[2], *subGain[2];

    double fs = 44100.0;
    std::atomic<double> sampleRateHz { 44100.0 };
    // Align: [path][lane] ; each path has two sections
    Section sections[2][2][2];
    SectionCache secCache[2][2];
    Delay delays[2][2];
    // Sub/Top
    dsp::Biquad lo[2][2], hi[2][2];
    Delay subDelays[2];
    float xoverCache = -1.0f;

    // capture
    std::vector<float> capA, capB;
    int capLen = 0, capPos = 0;
    std::atomic<bool> captureReady { false };
    bool lastCapture = false;

    core::PresetManager presets;
};
} // namespace ofx::phasealign
