#include "FeedbackSuppressorEditor.h"

#include "FeedbackSuppressorIds.h"

#include <ofx/core/Translations.h>

namespace ofx::feedbacksuppressor
{
using namespace gui::theme;

int NotchList::slotAt (juce::Point<int> p) const
{
    const int col = p.x * 2 / juce::jmax (1, getWidth());
    const int row = p.y / kRowH;
    if (row < 0 || row >= kRows || col < 0 || col > 1)
        return -1;
    return col * kRows + row;
}

void NotchList::paint (juce::Graphics& g)
{
    g.setFont (12.0f);
    const int colW = getWidth() / 2;
    for (int i = 0; i < kMaxSlots; ++i)
    {
        const auto info = proc.getNotchInfo (i);
        const juce::Rectangle<int> r ((i / kRows) * colW, (i % kRows) * kRowH, colW - 6, kRowH - 2);
        g.setColour (panelRaised.withAlpha (info.state ? 1.0f : 0.4f));
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
        if (info.state == 0)
        {
            g.setColour (textDim);
            g.drawText ("-", r.reduced (6, 0), juce::Justification::centredLeft);
            continue;
        }
        g.setColour (info.state == 2 ? sage : copper);
        g.fillRect (r.withWidth (3));
        g.setColour (text);
        const juce::String f = info.freq >= 1000.0f ? juce::String (info.freq / 1000.0f, 2) + " kHz"
                                                    : juce::String ((int) std::lround (info.freq)) + " Hz";
        g.drawText (f, r.reduced (8, 0), juce::Justification::centredLeft);
        g.drawText (juce::String (info.depthDb, 1) + " dB", r.reduced (8, 0), juce::Justification::centredRight);
        if (info.state >= 2)
        {
            g.setColour (info.state == 2 ? sage : textDim);
            g.drawText (info.state == 2 ? ofx::tr ("fb.locked") : ofx::tr ("fb.fixed"),
                        r.withTrimmedLeft (r.getWidth() / 2 - 16).withWidth (40), juce::Justification::centred);
        }
    }
    g.setColour (textDim);
    g.setFont (11.0f);
    g.drawFittedText (ofx::tr ("fb.hint"), 0, kRows * kRowH + 4, getWidth(), 28, juce::Justification::centredLeft, 2);
}

void NotchList::mouseDown (const juce::MouseEvent& e)
{
    const int i = slotAt (e.getPosition());
    if (i < 0 || proc.getNotchInfo (i).state == 0)
        return;
    if (e.mods.isPopupMenu())
        proc.requestDelete (i);
    else
        proc.requestToggleLock (i);
}

FeedbackSuppressorEditor::FeedbackSuppressorEditor (FeedbackSuppressorProcessor& p)
    : OfxEditorBase (p, 700, 332),
      proc (p),
      header (p.getState(), p.getPresets(), "Feedback Suppressor", copper),
      pDetect ("panel.detect", copper), pNotch ("panel.notch", copper), pList ("panel.list", sage),
      pMeters ("panel.meters", sage),
      kSens (p.getState(), ids::sensitivity, "k.sensitivity", copper),
      kMax (p.getState(), ids::maxNotches, "k.maxNotches", copper),
      kDepth (p.getState(), ids::notchDepth, "k.depth", copper),
      kWidth (p.getState(), ids::notchWidth, "k.width", copper),
      kRel (p.getState(), ids::release, "k.release", copper),
      kOut (p.getState(), ids::gainOut, "k.out", sage),
      cMode (p.getState(), ids::mode, "c.mode"),
      tReset (p.getState(), ids::reset, "t.reset", sage),
      list (p),
      meter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 700, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pDetect, 8, 48, 320, 134);
    place (cMode, 16, 76, 92, 36);
    place (tReset, 16, 126, 92, 24);
    place (kSens, 114, 76, 92, 100);
    place (kMax, 212, 76, 92, 100);
    place (pNotch, 8, 190, 320, 134);
    place (kDepth, 14, 218, 76, 100);
    place (kWidth, 92, 218, 76, 100);
    place (kRel, 170, 218, 76, 100);
    place (kOut, 248, 218, 76, 100);
    place (pList, 336, 48, 296, 276);
    place (list, 344, 76, 280, 240);
    place (pMeters, 640, 48, 52, 276);
    place (meter, 646, 76, 40, 240);
    finishSetup();
    startTimerHz (30);
}

FeedbackSuppressorEditor::~FeedbackSuppressorEditor()
{
    stopTimer();
}

void FeedbackSuppressorEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    if (proc.takeResetDone())
        if (auto* prm = proc.getState().getParameter (ids::reset))
            prm->setValueNotifyingHost (0.0f);
    list.refresh();
}
} // namespace ofx::feedbacksuppressor
