// OfficinaFX Synth - the editor. GPLv3.
#pragma once

#include "SynthViews.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/TabBar.h>

namespace ofx::synth
{
class SynthEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    static constexpr int kWidth = 1240, kHeight = 800;
    enum Page { pageLfo, pageMatrix, pageFx, pageArp, pageVoice, kNumPages };

    explicit SynthEditor (SynthProcessor&);
    ~SynthEditor() override;

    /** For the pictures of the tests: the page of the lower tabs. */
    void showPage (int page);

private:
    /** The suite's look with the combo menus kept inside the window. */
    struct InnerLook : gui::OfxLookAndFeel
    {
        juce::Component* inside = nullptr;
        /** The bar of an amount starts from the middle. */
        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float pos, float minPos, float maxPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        juce::PopupMenu::Options getOptionsForComboBoxPopupMenu (juce::ComboBox& box, juce::Label& label) override
        {
            return gui::OfxLookAndFeel::getOptionsForComboBoxPopupMenu (box, label).withParentComponent (inside);
        }
    };

    void timerCallback() override;
    void placeFx();
    void moveFx (int slot, int to);
    void showEnvelope (int index);

    template <typename T>
    T& keep (std::unique_ptr<T> c)
    {
        T& ref = *c;
        owned.push_back (std::move (c));
        return ref;
    }
    Section& section (juce::Component& parent, const juce::String& key, juce::Rectangle<int> bounds, int onParam = -1);
    void knob (Section&, int index, const juce::String& key, int x, int y, int w = 48);
    void choice (Section&, int index, const juce::String& key, int x, int y, int w);
    void toggle (Section&, int index, const juce::String& key, int x, int y, int w);
    void display (Section&, std::unique_ptr<Display>, int x, int y, int w, int h);
    int fxAt (int slot) const;

    SynthProcessor& proc;
    InnerLook look;
    gui::OfxHeaderBar header;
    gui::TabBar tabs, envTabs;
    Keyboard keyboard;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::array<juce::Component, kNumPages> pages;
    std::array<juce::Component*, kEnvCount> envPages {};
    std::array<Section*, kNumFx> fxSections {};
    std::vector<Display*> displays;
    std::vector<ArpStep*> steps;
    std::unique_ptr<gui::OfxMeter> meter;
    std::array<int, kNumFx> shownOrder {};
};
} // namespace ofx::synth
