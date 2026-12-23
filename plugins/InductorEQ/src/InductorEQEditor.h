#pragma once

#include "InductorEQProcessor.h"
#include <ofx/gui/UiKit.h>

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <array>
#include <memory>

namespace ofx::inductoreq
{
/** Base size 820 x 500. Rust accent, riveted faceplate panels, serrated caps with engraved step scales. */
class InductorEQEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit InductorEQEditor (InductorEQProcessor& processor);
    ~InductorEQEditor() override;

private:
    void timerCallback() override;
    void showModel (int model);
    void refreshCurve();
    uikit::DialKnob& dial (const char* id, const char* key, juce::Rectangle<int> bounds, int group, const std::vector<float>* list = nullptr,
                           bool bipolar = false);
    uikit::LampSwitch& lamp (const char* id, const char* key, juce::Rectangle<int> bounds, int group);
    void addFixedLabel (const juce::String& text, juce::Rectangle<int> bounds, int group);

    class Faceplate : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
        void setScrews (std::vector<juce::Point<float>> p) { screws = std::move (p); }
        std::vector<juce::Point<float>> screws;
    };

    InductorEQProcessor& proc;
    gui::OfxHeaderBar header;
    std::array<gui::OfxPanel, 4> panels;
    gui::OfxPanel preampPanel, curvePanel;
    uikit::CurveView curve;
    uikit::Segmented modelSelect;
    std::unique_ptr<uikit::Segmented> stereoSelect;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::array<std::vector<juce::Component*>, 4> groups;
    Faceplate faceplate;

    std::array<std::array<eqkit::Bq, kStages>, 2> bq {};
    std::array<std::array<bool, kStages>, 2> bqOn {};
    bool showSecond = false;
    int shownModel = -1;
    double lastHash = -1.0;
};
} // namespace ofx::inductoreq
