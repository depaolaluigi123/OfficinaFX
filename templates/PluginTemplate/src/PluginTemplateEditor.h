#pragma once

#include "PluginTemplateProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::pluginTemplate
{
/** Base size 360 x 240; OfxEditorBase scales everything when the user resizes the window. */
class PluginTemplateEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PluginTemplateEditor (PluginTemplateProcessor& processor);
    ~PluginTemplateEditor() override;

private:
    void timerCallback() override;

    PluginTemplateProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panel;
    gui::OfxKnob gainKnob;
    gui::OfxChoice modeChoice;
    gui::OfxMeter meter;
};
} // namespace ofx::pluginTemplate