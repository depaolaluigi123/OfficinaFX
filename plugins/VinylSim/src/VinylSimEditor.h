#pragma once

#include "VinylSimProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::vinylsim
{
class VinylSimEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit VinylSimEditor (VinylSimProcessor& processor);
    ~VinylSimEditor() override;

private:
    void timerCallback() override;

    VinylSimProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel deckPanel, surfacePanel, chainPanel;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    std::vector<std::unique_ptr<gui::OfxChoice>> choices;
    gui::OfxToggle stopToggle;
    gui::OfxMeter meter;
};
} // namespace ofx::vinylsim
