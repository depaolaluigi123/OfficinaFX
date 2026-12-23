#pragma once

#include "LoFiProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <memory>
#include <vector>

namespace ofx::lofi
{
class LoFiEditor : public gui::OfxEditorBase
{
public:
    explicit LoFiEditor (LoFiProcessor& processor);

private:
    gui::OfxHeaderBar header;
    gui::OfxPanel crushPanel, tonePanel;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    gui::OfxChoice aliasChoice;
    gui::OfxToggle linkToggle;
};
} // namespace ofx::lofi
