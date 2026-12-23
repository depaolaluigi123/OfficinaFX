#include "PhaseAlignEditor.h"

#include "PhaseAlignIds.h"

namespace ofx::phasealign
{
using namespace gui::theme;

void WaveOverlay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    if (! result.valid || result.overlayA.empty())
    {
        g.setColour (textDim);
        g.setFont (11.0f);
        g.drawText (ofx::tr ("t.noCapture"), getLocalBounds(), juce::Justification::centred);
        return;
    }
    const float mid = r.getCentreY(), amp = r.getHeight() * 0.42f;
    auto draw = [&] (const std::vector<float>& v, juce::Colour c, float thick)
    {
        juce::Path p;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const float x = r.getX() + 2.0f + (r.getWidth() - 4.0f) * (float) i / (float) (v.size() - 1);
            const float y = mid - juce::jlimit (-1.0f, 1.0f, v[i]) * amp;
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (thick));
    };
    draw (result.overlayB, sage.withAlpha (0.25f), 1.0f);
    draw (result.overlayBAligned, sage, 1.2f);
    draw (result.overlayA, copper, 1.2f);
}

PhaseAlignEditor::PathUi::PathUi (PhaseAlignEditor& e, const char* panelKey, const char* fl, const char* ga, const char* de,
                                  const char* t1, const char* f1, const char* qq1, const char* t2, const char* f2, const char* qq2)
    : panel (panelKey, copper),
      flip (e.proc.getState(), fl, "t.flip", copper),
      gain (e.proc.getState(), ga, "k.gain", copper),
      delay (e.proc.getState(), de, "k.delay", copper),
      type1 (e.proc.getState(), t1, "c.apType1"),
      type2 (e.proc.getState(), t2, "c.apType2"),
      freq1 (e.proc.getState(), f1, "k.apFreq", copper),
      q1 (e.proc.getState(), qq1, "k.apQ", copper),
      freq2 (e.proc.getState(), f2, "k.apFreq", copper),
      q2 (e.proc.getState(), qq2, "k.apQ", copper)
{
}

PhaseAlignEditor::PhaseAlignEditor (PhaseAlignProcessor& p)
    : OfxEditorBase (p, 760, 470),
      proc (p),
      header (p.getState(), p.getPresets(), "Phase Align", copper),
      modeChoice (p.getState(), ids::mode, "c.mode"),
      monitorChoice (p.getState(), ids::monitor, "c.monitor"),
      xoverPanel ("panel.xover", copper),
      subLPanel ("panel.subL", copper),
      subRPanel ("panel.subR", copper),
      xoverKnob (p.getState(), ids::xover, "k.xover", copper),
      subDelayL (p.getState(), ids::subDelayL, "k.subDelay", copper),
      subGainL (p.getState(), ids::subGainL, "k.subGain", copper),
      subDelayR (p.getState(), ids::subDelayR, "k.subDelay", copper),
      subGainR (p.getState(), ids::subGainR, "k.subGain", copper),
      linkToggle (p.getState(), ids::subLink, "t.link", copper),
      soloTops (p.getState(), ids::soloTops, "t.soloTops", copper),
      soloSubs (p.getState(), ids::soloSubs, "t.soloSubs", copper),
      subPhaseL (p.getState(), ids::subPhaseL, "t.flip", copper),
      subPhaseR (p.getState(), ids::subPhaseR, "t.flip", copper)
{
    pathA = std::make_unique<PathUi> (*this, "panel.pathA", ids::aPhaseFlip, ids::aGain, ids::aDelay, ids::aApType1, ids::aApFreq1,
                                      ids::aApQ1, ids::aApType2, ids::aApFreq2, ids::aApQ2);
    pathB = std::make_unique<PathUi> (*this, "panel.pathB", ids::bPhaseFlip, ids::bGain, ids::bDelay, ids::bApType1, ids::bApFreq1,
                                      ids::bApQ1, ids::bApType2, ids::bApFreq2, ids::bApQ2);

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 760, 40);
    content.addAndMakeVisible (modeChoice);
    modeChoice.setBounds (16, 58, 110, 34);
    content.addAndMakeVisible (monitorChoice);
    monitorChoice.setBounds (132, 58, 110, 34);
    content.addAndMakeVisible (captureButton);
    captureButton.setBounds (252, 54, 104, 28);
    captureButton.onClick = [this]
    {
        captureConsumed = false;
        setParam (ids::capture, 0.0f);
        setParam (ids::capture, 1.0f);
    };
    content.addAndMakeVisible (applyButton);
    applyButton.setBounds (252, 86, 104, 28);
    applyButton.onClick = [this] { applyCapture(); };
    content.addAndMakeVisible (resultLabel);
    resultLabel.setBounds (364, 52, 112, 62);
    resultLabel.setFont (juce::Font (11.0f));
    resultLabel.setColour (juce::Label::textColourId, text);
    resultLabel.setJustificationType (juce::Justification::topLeft);
    content.addAndMakeVisible (overlay);
    overlay.setBounds (484, 52, 264, 62);

    auto place = [this] (PathUi& u, int px, int w)
    {
        u.panel.setBounds (px, 120, w, 342);
        content.addAndMakeVisible (u.panel);
        content.addAndMakeVisible (u.flip);
        u.flip.setBounds (px + 12, 178, 110, 28);
        content.addAndMakeVisible (u.gain);
        u.gain.setBounds (px + 130, 148, 90, 96);
        content.addAndMakeVisible (u.delay);
        u.delay.setBounds (px + 226, 148, 90, 96);
        content.addAndMakeVisible (u.type1);
        u.type1.setBounds (px + 10, 280, 104, 34);
        content.addAndMakeVisible (u.freq1);
        u.freq1.setBounds (px + 130, 248, 90, 96);
        content.addAndMakeVisible (u.q1);
        u.q1.setBounds (px + 226, 248, 90, 96);
        content.addAndMakeVisible (u.type2);
        u.type2.setBounds (px + 10, 380, 104, 34);
        content.addAndMakeVisible (u.freq2);
        u.freq2.setBounds (px + 130, 350, 90, 96);
        content.addAndMakeVisible (u.q2);
        u.q2.setBounds (px + 226, 350, 90, 96);
    };
    place (*pathA, 8, 366);
    place (*pathB, 382, 370);

    xoverPanel.setBounds (8, 120, 220, 342);
    subLPanel.setBounds (236, 120, 250, 342);
    subRPanel.setBounds (494, 120, 258, 342);
    for (juce::Component* c : { (juce::Component*) &xoverPanel, (juce::Component*) &subLPanel, (juce::Component*) &subRPanel })
        content.addAndMakeVisible (c);
    content.addAndMakeVisible (xoverKnob);
    xoverKnob.setBounds (60, 152, 100, 112);
    content.addAndMakeVisible (linkToggle);
    linkToggle.setBounds (24, 290, 150, 28);
    content.addAndMakeVisible (soloTops);
    soloTops.setBounds (24, 330, 150, 28);
    content.addAndMakeVisible (soloSubs);
    soloSubs.setBounds (24, 370, 150, 28);
    content.addAndMakeVisible (subPhaseL);
    subPhaseL.setBounds (252, 160, 120, 28);
    content.addAndMakeVisible (subDelayL);
    subDelayL.setBounds (252, 220, 100, 110);
    content.addAndMakeVisible (subGainL);
    subGainL.setBounds (366, 220, 100, 110);
    content.addAndMakeVisible (subPhaseR);
    subPhaseR.setBounds (510, 160, 120, 28);
    content.addAndMakeVisible (subDelayR);
    subDelayR.setBounds (510, 220, 100, 110);
    content.addAndMakeVisible (subGainR);
    subGainR.setBounds (624, 220, 100, 110);

    finishSetup();
    updateVisibility();
    timerCallback();
    startTimerHz (30);
}

PhaseAlignEditor::~PhaseAlignEditor()
{
    stopTimer();
}

void PhaseAlignEditor::setParam (const char* id, float v)
{
    if (auto* p = proc.getState().getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void PhaseAlignEditor::applyCapture()
{
    if (! lastResult.valid)
        return;
    setParam (ids::aDelay, (float) lastResult.lagMs);
    setParam (ids::bDelay, 0.0f);
    if (lastResult.inverted)
    {
        const bool cur = proc.getState().getRawParameterValue (ids::bPhaseFlip)->load() > 0.5f;
        setParam (ids::bPhaseFlip, cur ? 0.0f : 1.0f);
    }
}

void PhaseAlignEditor::updateVisibility()
{
    const bool align = (int) proc.getState().getRawParameterValue (ids::mode)->load() == kAlign;
    for (juce::Component* c : { (juce::Component*) &monitorChoice, (juce::Component*) &captureButton, (juce::Component*) &applyButton,
                                (juce::Component*) &resultLabel, (juce::Component*) &overlay })
        c->setVisible (align);
    for (auto* u : { pathA.get(), pathB.get() })
        for (juce::Component* c : { (juce::Component*) &u->panel, (juce::Component*) &u->flip, (juce::Component*) &u->gain, (juce::Component*) &u->delay,
                                    (juce::Component*) &u->type1, (juce::Component*) &u->type2, (juce::Component*) &u->freq1,
                                    (juce::Component*) &u->q1, (juce::Component*) &u->freq2, (juce::Component*) &u->q2 })
            c->setVisible (align);
    for (juce::Component* c : { (juce::Component*) &xoverPanel, (juce::Component*) &subLPanel, (juce::Component*) &subRPanel,
                                (juce::Component*) &xoverKnob, (juce::Component*) &subDelayL, (juce::Component*) &subGainL,
                                (juce::Component*) &subDelayR, (juce::Component*) &subGainR, (juce::Component*) &linkToggle,
                                (juce::Component*) &soloTops, (juce::Component*) &soloSubs, (juce::Component*) &subPhaseL,
                                (juce::Component*) &subPhaseR })
        c->setVisible (! align);
}

void PhaseAlignEditor::timerCallback()
{
    const int mode = (int) proc.getState().getRawParameterValue (ids::mode)->load();
    if (mode != lastMode)
    {
        lastMode = mode;
        updateVisibility();
    }
    captureButton.setButtonText (ofx::tr (proc.isCaptureRecording() ? "t.capturing" : "b.capture"));
    applyButton.setButtonText (ofx::tr ("b.apply"));
    if (! captureConsumed && proc.isCaptureReady())
    {
        captureConsumed = true;
        lastResult = proc.computeCapture();
        overlay.setResult (lastResult);
        setParam (ids::capture, 0.0f);
    }
    if (lastResult.valid)
        resultLabel.setText (ofx::tr ("t.result") + ": " + juce::String (lastResult.lagMs, 2) + " ms (" + juce::String (lastResult.lagSamples)
                                 + ")\n" + ofx::tr ("t.corr") + ": " + juce::String (lastResult.correlation, 2)
                                 + (lastResult.inverted ? "\n" + ofx::tr ("t.inverted") : juce::String()),
                             juce::dontSendNotification);
    else
        resultLabel.setText (ofx::tr ("t.noCapture"), juce::dontSendNotification);
}
} // namespace ofx::phasealign
