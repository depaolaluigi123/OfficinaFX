#pragma once

#include "FilterProcessor.h"
#include <ofx/gui/UiKit.h>

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/StepSequencerView.h>

#include <memory>
#include <vector>

namespace ofx::filter
{
/** Base size 900 x 560. Violet accent: response display, modulation sources laid out as separate modules. */
class FilterEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit FilterEditor (FilterProcessor& processor);
    ~FilterEditor() override;

private:
    void timerCallback() override;
    gui::OfxKnob& knob (const char* id, const char* key, juce::Rectangle<int> r);
    gui::OfxChoice& choice (const char* id, const char* key, juce::Rectangle<int> r);
    gui::OfxToggle& toggle (const char* id, const char* key, juce::Rectangle<int> r);
    void syncSteps();

    FilterProcessor& proc;
    gui::OfxHeaderBar header;
    std::vector<std::unique_ptr<gui::OfxPanel>> panels;
    uikit::CurveView curve;
    gui::StepSequencerView seqView;
    std::vector<std::unique_ptr<juce::Component>> owned;
    bool draggingSeq = false;
};
} // namespace ofx::filter
