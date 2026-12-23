// Officina Smooth Compressor - editor (base size 880 x 404): scrolling reduction history, transfer curve, controls.
#pragma once

#include "SmoothCompressorProcessor.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <memory>
#include <vector>

namespace ofx::smoothcompressor
{
/** Gain reduction over the last ~8 seconds, scrolling right to left, hanging from the top edge. */
class GrHistory : public juce::Component
{
public:
    GrHistory();
    void push (float db);
    void paint (juce::Graphics&) override;

private:
    std::vector<float> values;
    size_t head = 0;
};

/** Static input/output curve of the compressor with a dot at the current operating point. */
class TransferView : public juce::Component
{
public:
    void setCurve (float thresholdDb, float ratio, float kneeDb);
    void setPoint (float inDb, float grDb);
    void paint (juce::Graphics&) override;

private:
    float thr = -18.0f, ratio = 3.0f, knee = 2.0f, pointIn = -100.0f, pointGr = 0.0f;
};

class SmoothCompressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit SmoothCompressorEditor (SmoothCompressorProcessor& processor);
    ~SmoothCompressorEditor() override;

    void refreshFromMeters();

private:
    struct Item
    {
        juce::Component* component;
        juce::Rectangle<int> normal, simple;
        bool inSimple;
    };

    void timerCallback() override { refreshFromMeters(); }
    void applyLayout (bool simple);
    template <class T, class... Args>
    T* add (const juce::Rectangle<int>& normal, const juce::Rectangle<int>& simple, bool inSimple, Args&&... args);

    SmoothCompressorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel historyPanel, curvePanel, controlsPanel;
    GrHistory history;
    TransferView curve;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<Item> items;
    std::atomic<float>*simpleParam = nullptr, *thrParam = nullptr, *ratioParam = nullptr, *charParam = nullptr;
    bool lastSimple = false;
    float inLevel = -100.0f;
};
} // namespace ofx::smoothcompressor
