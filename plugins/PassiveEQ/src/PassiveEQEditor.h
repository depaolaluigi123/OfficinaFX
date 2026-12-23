#pragma once

#include "PassiveEQProcessor.h"
#include <ofx/gui/UiKit.h>

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <array>
#include <memory>

namespace ofx::passiveeq
{
/** Base size 880 x 480. Olive accent, large dials with engraved 0-10 scales and stepped frequency selectors. */
class PassiveEQEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PassiveEQEditor (PassiveEQProcessor& processor);
    ~PassiveEQEditor() override;

private:
    void timerCallback() override;
    void refreshCurve();
    uikit::DialKnob& dial (const char* id, const char* key, juce::Rectangle<int> bounds, bool isProgram, bool isMid,
                           const std::vector<float>* list = nullptr, bool tenScale = false);

    PassiveEQProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel programPanel, midPanel, outputPanel;
    uikit::CurveView curve;
    uikit::Segmented sectionSelect;
    std::vector<std::unique_ptr<juce::Component>> owned;

    std::array<eqkit::Bq, kStages> bq {};
    std::array<bool, kStages> bqOn {};
    double lastHash = -1.0;
    int lastSection = -1;
};
} // namespace ofx::passiveeq
