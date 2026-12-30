#pragma once

#include "PitchShifterProcessor.h"

#include <array>

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::pitchshifter
{
/** Base size 1000 x 568. */
class PitchShifterEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PitchShifterEditor (PitchShifterProcessor& processor);
    ~PitchShifterEditor() override;

private:
    void timerCallback() override;
    void setGroupEnabled (const std::vector<juce::Component*>& group, bool on);

    PitchShifterProcessor& proc;
    gui::OfxHeaderBar header;
    std::vector<std::unique_ptr<gui::OfxPanel>> panels;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    std::vector<std::unique_ptr<gui::OfxToggle>> toggles;
    std::vector<std::unique_ptr<gui::OfxChoice>> choices;
    juce::Label intervalLabel, hintLabel;
    std::array<juce::Label, ids::kVoices> voiceInterval;
    std::vector<juce::Component*> scaleCtrls;
    std::vector<juce::Component*> shiftGroup, harmonyGroup;
    std::vector<juce::Component*> formantCtrls, voiceFormantCtrls; // greyed out while Low latency is selected
    int shownMode = -1, shownQuality = -1, shownFollow = -1;
};
} // namespace ofx::pitchshifter
