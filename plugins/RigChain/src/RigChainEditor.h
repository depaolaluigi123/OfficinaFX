// OfficinaFX Rig Chain - editor. GPLv3.
#pragma once

#include "PedalBox.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::rigchain
{
/** Base size 1120 x 720; a wider window shows more places, up to all 16 of a section at kMaxWidth. */
class RigChainEditor : public gui::OfxEditorBase,
                       public juce::DragAndDropContainer,
                       private gui::LanguageAware,
                       private juce::Timer
{
public:
    static constexpr int kBaseWidth = 1120, kMaxWidth = 2080;

    explicit RigChainEditor (RigChainProcessor&);
    ~RigChainEditor() override;

    void resized() override;

    /** Brings every box in line with the parameters and the files (also run by a timer). */
    void refresh();
    PedalBox& getBox (int position) { return *boxes[(size_t) position]; }
    juce::Viewport& getViewport (int section) { return rows[(size_t) section].view; }

    /** Menu 1..16 of the number of places of a section. */
    void showPlacesMenu (int section);
    /** What choosing a number there does; a refusal opens the notice. */
    void choosePlaces (int section, int places);
    /** Scrolls the section so that the place is in view. */
    void reveal (int position);
    void showNotice (const juce::String& text) { notice.show (text); }
    bool isNoticeShown() const { return notice.isVisible(); }
    juce::String getNoticeText() const { return notice.message; }

private:
    void timerCallback() override;
    void languageChanged() override;
    void layoutWidthChanged (int width) override;

    /** The line that shows where the signal goes, behind the boxes. */
    struct Flow : juce::Component
    {
        Flow() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
    };

    /** Round power button of the amp: lit ring and symbol = on, dark = the amp is out of the chain. */
    struct PowerButton : juce::Button
    {
        PowerButton (juce::AudioProcessorValueTreeState& state, const juce::String& paramId);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
    };

    /** A message over the dimmed plugin; OK, Esc, Enter or a click outside close it. */
    struct Notice : juce::Component
    {
        Notice();
        void show (const juce::String&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        juce::Rectangle<int> panelArea() const { return getLocalBounds().withSizeKeepingCentre (420, 150); }
        juce::String message;
        juce::TextButton ok;
    };

    /** The boxes of one section, scrolled sideways when they are wider than the panel. */
    struct Row
    {
        juce::Viewport view;
        juce::Component strip;
        juce::Label caption;
        juce::TextButton places;
    };

    RigChainProcessor& proc;
    bool storeSize = false; ///< from the end of the constructor: sizes are the user's
    gui::OfxHeaderBar header;
    gui::OfxPanel prePanel, ampPanel, loopPanel, cabPanel;
    Flow flow;
    std::array<Row, 2> rows; // before the boxes, which are children of the strips
    std::vector<std::unique_ptr<PedalBox>> boxes;
    PowerButton ampPower;
    CompactFile cabPicker;
    gui::FilePicker ampPicker;
    std::vector<std::unique_ptr<gui::OfxKnob>> ampKnobs;
    gui::OfxToggle ampEq;
    gui::OfxMeter inMeter, outMeter;
    juce::Label cabHint;
    Notice notice;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace ofx::rigchain
