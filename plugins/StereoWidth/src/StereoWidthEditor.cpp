#include "StereoWidthEditor.h"

#include "StereoWidthIds.h"

#include <ofx/core/Translations.h>

namespace ofx::stereowidth
{
using namespace gui::theme;

StereoWidthEditor::StereoWidthEditor (StereoWidthProcessor& p)
    : OfxEditorBase (p, 780, 416),
      proc (p),
      header (p.getState(), p.getPresets(), "Stereo Width", copper),
      imagePanel ("p.image", copper),
      lowWidthPanel ("p.lowWidth", copper),
      spreadPanel ("p.spread", copper),
      scopePanel ("p.scope", copper),
      gain (p.getState(), ids::gain, "k.gain", copper),
      width (p.getState(), ids::width, "k.width", copper),
      rotation (p.getState(), ids::rotation, "k.rotation", copper),
      asymmetry (p.getState(), ids::asymmetry, "k.asymmetry", copper),
      midGain (p.getState(), ids::midGain, "k.midGain", copper),
      sideGain (p.getState(), ids::sideGain, "k.sideGain", copper),
      shuffle (p.getState(), ids::shuffle, "k.shuffle", copper),
      shuffleFreq (p.getState(), ids::shuffleFreq, "k.shuffleFreq", copper),
      bassTrim (p.getState(), ids::bassTrim, "k.bassTrim", copper),
      spreadLow (p.getState(), ids::spreadLow, "k.spreadLow", copper),
      spreadMid (p.getState(), ids::spreadMid, "k.spreadMid", copper),
      spreadHigh (p.getState(), ids::spreadHigh, "k.spreadHigh", copper),
      mix (p.getState(), ids::mix, "k.mix", copper),
      monoBelow (p.getState(), ids::monoBelow, "k.monoBelow", copper),
      inputFormat (p.getState(), ids::inputFormat, "c.inputFormat"),
      outputFormat (p.getState(), ids::outputFormat, "c.outputFormat"),
      mode (p.getState(), ids::mode, "c.mode"),
      swapLR (p.getState(), ids::swapLR, "t.swapLR", copper),
      invL (p.getState(), ids::invL, "t.invL", copper),
      invR (p.getState(), ids::invR, "t.invR", copper),
      midMute (p.getState(), ids::midMute, "t.midMute", copper),
      sideMute (p.getState(), ids::sideMute, "t.sideMute", copper),
      scope (copper)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 780, 40);
    for (auto* c : std::initializer_list<juce::Component*> { &imagePanel, &lowWidthPanel, &spreadPanel, &scopePanel })
        content.addAndMakeVisible (c);
    imagePanel.setBounds (8, 48, 580, 210);
    lowWidthPanel.setBounds (8, 266, 236, 142);
    spreadPanel.setBounds (252, 266, 336, 142);
    scopePanel.setBounds (598, 48, 174, 360);

    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    gui::OfxKnob* top[] = { &gain, &width, &rotation, &asymmetry, &midGain, &sideGain };
    for (int i = 0; i < 6; ++i)
        place (*top[i], 18 + 78 * i, 74, 72, 92);
    place (midMute, 18 + 78 * 4 + 6, 172, 66, 20); // under the Mid and Side knobs, 6 px below them
    place (sideMute, 18 + 78 * 5 + 6, 172, 66, 20);
    place (inputFormat, 18, 210, 100, 44);
    place (outputFormat, 126, 210, 100, 44);
    place (mode, 234, 210, 110, 44);
    place (swapLR, 352, 220, 76, 30);
    place (invL, 432, 220, 76, 30);
    place (invR, 510, 220, 76, 30);

    place (shuffle, 16, 296, 70, 100);
    place (shuffleFreq, 90, 296, 70, 100);
    place (bassTrim, 164, 296, 70, 100);
    gui::OfxKnob* sp[] = { &spreadLow, &spreadMid, &spreadHigh, &mix, &monoBelow };
    for (int i = 0; i < 5; ++i)
        place (*sp[i], 258 + 66 * i, 296, 64, 100);

    place (scope, 610, 80, 150, 150);
    place (corr, 610, 242, 150, 28);
    widthLabel.setJustificationType (juce::Justification::centred);
    widthLabel.setColour (juce::Label::textColourId, text);
    place (widthLabel, 606, 280, 158, 24);

    finishSetup();
    startTimerHz (30);
}

StereoWidthEditor::~StereoWidthEditor()
{
    stopTimer();
}

void StereoWidthEditor::timerCallback()
{
    float l[512], r[512];
    for (int guard = 0; guard < 16; ++guard)
    {
        const int n = proc.popScope (l, r, 512);
        if (n == 0)
            break;
        scope.pushSamples (l, r, n);
    }
    scope.refresh();
    corr.setValue (proc.getCorrelation());
    widthLabel.setText (tr ("m.width") + ": " + juce::String (juce::roundToInt (proc.getMeasuredWidth())) + " %",
                        juce::dontSendNotification);
}
} // namespace ofx::stereowidth
