#pragma once

#include "ConsoleEQProcessor.h"
#include <ofx/gui/UiKit.h>

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <array>
#include <memory>

namespace ofx::consoleeq
{
/** Base size 800 x 480. Brass accent, channel-strip modules with engraved knob scales. */
class ConsoleEQEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ConsoleEQEditor (ConsoleEQProcessor& processor);
    ~ConsoleEQEditor() override;

private:
    void timerCallback() override;
    void refreshCurve();
    uikit::DialKnob& dial (const char* id, const char* key, juce::Rectangle<int> bounds, bool bipolar = false);
    uikit::LampSwitch& lamp (const char* id, const char* key, juce::Rectangle<int> bounds);

    ConsoleEQProcessor& proc;
    gui::OfxHeaderBar header;
    std::array<gui::OfxPanel, 6> panels;
    gui::OfxPanel curvePanel;
    uikit::CurveView curve;
    uikit::Segmented flavourSelect;
    std::vector<std::unique_ptr<juce::Component>> owned;

    std::array<eqkit::Bq, kStages> bq {};
    std::array<bool, kStages> bqOn {};
    double lastHash = -1.0;
};
} // namespace ofx::consoleeq
