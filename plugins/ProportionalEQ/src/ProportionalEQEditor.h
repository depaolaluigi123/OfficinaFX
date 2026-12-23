#pragma once

#include "ProportionalEQProcessor.h"
#include <ofx/gui/UiKit.h>

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <array>
#include <memory>

namespace ofx::proportionaleq
{
/** Base size 760 x 480. Teal accent, detent dials with engraved frequency scales. */
class ProportionalEQEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ProportionalEQEditor (ProportionalEQProcessor& processor);
    ~ProportionalEQEditor() override;

private:
    void timerCallback() override;
    void showLayout (int layout);
    void refreshCurve();
    uikit::DialKnob& addDial (const char* id, const char* key, juce::Rectangle<int> bounds, int group, int steps = 0,
                              const std::vector<float>* list = nullptr, bool bipolar = false);
    uikit::LampSwitch& addSwitch (const char* id, const char* key, juce::Rectangle<int> bounds, int group);

    ProportionalEQProcessor& proc;
    gui::OfxHeaderBar header;
    std::array<gui::OfxPanel, 3> panels; // std::array: GCC 8 and 10 reject the initialisation of a plain array
    gui::OfxPanel outputPanel, layoutPanel;
    uikit::CurveView curve;
    uikit::Segmented layoutSelect;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::array<std::vector<juce::Component*>, 3> groups;
    std::unique_ptr<uikit::DialKnob> analogDial, outDial;
    std::unique_ptr<uikit::LampSwitch> inSwitch, polaritySwitch, steppedSwitch, limitSwitch;

    std::array<eqkit::Bq, kStages> bq {};
    std::array<bool, kStages> bqOn {};
    int shownLayout = -1;
    double lastHash = -1.0;
};
} // namespace ofx::proportionaleq
