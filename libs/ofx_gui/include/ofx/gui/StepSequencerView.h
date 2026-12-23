// OfficinaFX - step sequencer display/editor (up to 32 steps). GPLv3.
#pragma once

#include <ofx/gui/Theme.h>

#include <array>
#include <functional>

namespace ofx::gui
{
/** Row of vertical bars, one per step; click or drag to paint values. Values are normalised 0..1.
    In bipolar mode the bars grow from the centre line (0.5 = no change). Right click / double click
    resets a step to the default value (0, or 0.5 when bipolar). The step that is currently playing is
    highlighted with setCurrentStep (call it from the GUI timer using the position the processor
    publishes through a MeterSource slot). Groups of 4 steps are separated by a stronger line. */
class StepSequencerView : public juce::Component
{
public:
    static constexpr int kMaxSteps = 32;

    explicit StepSequencerView (juce::Colour accent = theme::copper);

    void setNumSteps (int n);
    int getNumSteps() const noexcept { return numSteps; }

    void setBipolar (bool b);
    bool isBipolar() const noexcept { return bipolar; }

    void setStepValue (int step, float value, bool notify = false);
    float getStepValue (int step) const noexcept { return values[(size_t) step]; }

    /** Highlights a step (-1 = none). */
    void setCurrentStep (int step);

    std::function<void (int step, float value)> onStepChanged;
    std::function<void (bool begin)> onGesture;

    /** Step under an x coordinate (clamped), and normalised value for a y coordinate (top = 1). */
    static int stepAtX (float x, float width, int numSteps) noexcept;
    static float valueAtY (float y, float height) noexcept;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void paintAt (const juce::MouseEvent&);
    float defaultValue() const noexcept { return bipolar ? 0.5f : 0.0f; }

    juce::Colour accent;
    std::array<float, kMaxSteps> values {};
    int numSteps = 16, current = -1, lastPainted = -1;
    bool bipolar = false;
};
} // namespace ofx::gui
