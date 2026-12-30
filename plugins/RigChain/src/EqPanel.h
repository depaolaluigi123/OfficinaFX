// OfficinaFX Rig Chain - the sliders and frequency fields of an equaliser pedal. GPLv3.
#pragma once

#include "RigChainProcessor.h"

#include <ofx/gui/ValueEntry.h>

#include <functional>
#include <memory>

namespace ofx::rigchain
{
/** Frequency under a slider: drag, wheel, right click to type, double click = the default one. */
class FrequencyField : public juce::Component
{
public:
    FrequencyField (juce::RangedAudioParameter&, const KnobDef&);

    /** The default of this band for the present number of bands. */
    void setDefault (double hz);
    double getHz() const;
    bool isCustom() const;
    juce::String getText() const;
    void applyText (const juce::String& typed);
    gui::ValueEntry& getEntry() noexcept { return entry; }
    std::function<void()> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static juce::String format (double hz);

private:
    float position (double hz) const { return knobPosition (def, (float) hz); }

    KnobDef def;
    double fallback = 1000.0;
    float value = 0.0f, dragNorm = 0.0f, lastY = 0.0f;
    bool rightPress = false, dragging = false;
    juce::ParameterAttachment attachment;
    gui::ValueEntry entry;
};

/** All the sliders of one equaliser: the bands, and the output level set apart at the right. */
class EqPanel : public juce::Component
{
public:
    EqPanel (RigChainProcessor&, int position);

    /** Brings number of bands, ranges and default frequencies in line with the pedal. */
    void refresh (const PedalData&);
    /** "400 Hz  +3.5 dB" of the control under the mouse, else empty. */
    juce::String getReadout() const { return readout; }
    std::function<void()> onReadout;

    juce::Slider& getSlider (int band) { return *sliders[(size_t) band]; }
    juce::Slider& getLevelSlider() { return *sliders[eq::kBands]; }
    FrequencyField& getField (int band) { return *fields[(size_t) band]; }
    int getNumBands() const noexcept { return bands; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void updateReadout();
    juce::Rectangle<int> column (int band) const;

    std::array<std::unique_ptr<gui::ValueSlider>, eq::kBands + 1> sliders; ///< the last one is the level
    std::array<std::unique_ptr<juce::ParameterAttachment>, eq::kBands + 1> attachments;
    std::array<std::unique_ptr<FrequencyField>, eq::kBands> fields;
    int bands = 0, shownType = -1;
    double range = 0.0, levelRange = 0.0;
    juce::String readout;
};
} // namespace ofx::rigchain
