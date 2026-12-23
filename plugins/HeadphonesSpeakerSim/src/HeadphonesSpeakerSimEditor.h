#pragma once

#include "HeadphonesSpeakerSimProcessor.h"
#include "HeadphonesSpeakerSimView.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::headphonesspeakersim
{
/** Base size 660 x 400: banner, top view with the two speakers, space knobs, tone and output. */
class HeadphonesSpeakerSimEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit HeadphonesSpeakerSimEditor (HeadphonesSpeakerSimProcessor& processor);
    ~HeadphonesSpeakerSimEditor() override;

private:
    void timerCallback() override;

    HeadphonesSpeakerSimProcessor& proc;
    gui::OfxHeaderBar header;
    HeadphonesSpeakerSimBanner banner;
    gui::OfxPanel panelSpeakers, panelSpace, panelOut;
    HeadphonesSpeakerSimView view;
    gui::OfxMeter meterIn, meterOut;
    gui::OfxKnob angleKnob, distanceKnob, roomKnob, headKnob, bassKnob, amountKnob, outKnob;
    gui::OfxChoice checkChoice;
};
} // namespace ofx::headphonesspeakersim
