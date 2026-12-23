// OfficinaFX - stereo image displays: Goniometer and CorrelationMeter. GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>

#include <atomic>
#include <vector>

namespace ofx::gui
{
/** Vector scope (Lissajous): mid on the vertical axis, side on the horizontal axis (L/R diagonals).
    Audio thread: pushSamples(). GUI timer (30 Hz): refresh(), which drains the lock-free FIFO into
    a short history drawn with fading points. */
class Goniometer : public juce::Component
{
public:
    explicit Goniometer (juce::Colour accent = theme::copper);

    /** Lock-free; excess samples are dropped if the GUI is slow. Audio thread. */
    void pushSamples (const float* left, const float* right, int numSamples) noexcept;

    /** Moves the queued samples into the history and repaints. GUI thread. */
    void refresh();

    void clear();

    /** Position of a stereo sample inside `area` (gain 1.0 reaches the edge of the inscribed circle). */
    static juce::Point<float> sampleToPoint (float left, float right, juce::Rectangle<float> area) noexcept;

    void paint (juce::Graphics&) override;

private:
    static constexpr int kFifo = 8192, kHistory = 768;

    juce::Colour accent;
    std::vector<float> fifoL, fifoR;
    std::atomic<int> writeIndex { 0 }, readIndex { 0 };
    std::vector<juce::Point<float>> history; ///< (left, right), newest at the end
};

/** Horizontal correlation bar from -1 (out of phase) to +1 (mono). Feed it with
    ofx::dsp::StereoCorrelation::get() from the GUI timer. */
class CorrelationMeter : public juce::Component, private LanguageAware
{
public:
    CorrelationMeter() = default;

    /** -1 .. +1. The display smooths the value slightly. */
    void setValue (float correlation);
    float getValue() const noexcept { return shown; }

    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    float shown = 0.0f;
};
} // namespace ofx::gui
