// Officina Impulse Response Loader - editor (base size 1000 x 620).
#pragma once

#include "ImpulseResponseLoaderProcessor.h"

#include <ofx/gui/FilePicker.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::impulseresponseloader
{
/** Peak envelope of a loaded impulse response. */
class IrView : public juce::Component
{
public:
    void setInfo (const SlotInfo& i) { info = i; repaint(); }
    void paint (juce::Graphics&) override;

private:
    SlotInfo info;
};

class ImpulseResponseLoaderEditor : public gui::OfxEditorBase, private juce::Timer, private gui::LanguageAware
{
public:
    explicit ImpulseResponseLoaderEditor (ImpulseResponseLoaderProcessor& processor);
    ~ImpulseResponseLoaderEditor() override;
    void refresh();

private:
    void timerCallback() override { refresh(); }
    void languageChanged() override { refresh(); }

    struct Slot
    {
        std::unique_ptr<gui::OfxPanel> panel;
        std::unique_ptr<gui::OfxChoice> source;
        std::unique_ptr<gui::FilePicker> picker;
        juce::TextButton generate;
        juce::Label status;
        IrView view;
    };

    ImpulseResponseLoaderProcessor& proc;
    gui::OfxHeaderBar header;
    Slot slots[2];
    std::vector<std::unique_ptr<gui::OfxPanel>> panels;
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::impulseresponseloader
