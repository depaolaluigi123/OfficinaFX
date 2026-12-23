#include "FilterEditor.h"

namespace ofx::filter
{
namespace
{
    const juce::Colour accent { 0xffa77fe0 }; // violet
}

FilterEditor::FilterEditor (FilterProcessor& p)
    : OfxEditorBase (p, 900, 590), proc (p), header (p.getState(), p.getPresets(), "Filter", accent), seqView (accent)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 900, 40);

    auto panel = [this] (const char* key, juce::Rectangle<int> r)
    {
        auto pn = std::make_unique<gui::OfxPanel> (key, accent);
        pn->setBounds (r);
        content.addAndMakeVisible (*pn);
        panels.push_back (std::move (pn));
    };
    panel ("panel.response", { 10, 48, 400, 190 });
    panel ("panel.filter", { 418, 48, 472, 190 });
    panel ("panel.lfo", { 10, 246, 350, 170 });
    panel ("panel.seq", { 368, 246, 522, 170 });
    panel ("panel.env", { 10, 424, 350, 156 });
    panel ("panel.delay", { 368, 424, 328, 156 });
    panel ("panel.utility", { 704, 424, 186, 156 });

    // response display: the plotted curve follows the modulated cutoff published by the processor
    curve.accent = accent;
    curve.rangeDb = 30.0;
    curve.response = [this] (double hz)
    {
        return responseDb ((int) std::lround (proc.getState().getRawParameterValue (ids::type)->load()),
                           proc.getState().getRawParameterValue (ids::slope)->load() > 0.5f, (double) proc.getModulatedCutoff(),
                           (double) proc.getModulatedResonance(), proc.getCurrentSampleRate(), hz);
    };
    content.addAndMakeVisible (curve);
    curve.setBounds (18, 76, 384, 154);

    choice (ids::type, "c.type", { 428, 74, 130, 40 });
    choice (ids::slope, "c.slope", { 428, 122, 130, 40 });
    knob (ids::cutoff, "k.cutoff", { 570, 74, 100, 150 });
    knob (ids::resonance, "k.resonance", { 676, 74, 100, 150 });
    knob (ids::drive, "k.drive", { 782, 74, 100, 70 });
    knob (ids::crush, "k.crush", { 782, 150, 100, 70 });

    // LFO
    choice (ids::lfoShape, "c.lfoShape", { 18, 270, 104, 40 });
    toggle (ids::lfoSync, "s.lfoSync", { 18, 316, 104, 22 });
    choice (ids::lfoDiv, "c.lfoDiv", { 18, 342, 104, 44 });
    knob (ids::lfoRate, "k.lfoRate", { 130, 270, 84, 136 });
    knob (ids::lfoAmt, "k.lfoAmt", { 218, 270, 68, 64 });
    knob (ids::lfoRes, "k.lfoRes", { 288, 270, 68, 64 });
    knob (ids::stereoPhase, "k.stereoPhase", { 218, 340, 68, 64 });

    // sequencer
    seqView.setBounds (378, 272, 502, 74);
    content.addAndMakeVisible (seqView);
    seqView.onStepChanged = [this] (int step, float value)
    {
        if (auto* prm = proc.getState().getParameter (ids::step[step]))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    };
    seqView.onGesture = [this] (bool begin) { draggingSeq = begin; };
    choice (ids::seqRate, "c.seqRate", { 378, 360, 104, 44 });
    knob (ids::seqSteps, "k.seqSteps", { 490, 352, 76, 62 });
    knob (ids::seqSwing, "k.seqSwing", { 568, 352, 76, 62 });
    knob (ids::seqSmooth, "k.seqSmooth", { 646, 352, 76, 62 });
    knob (ids::seqAmt, "k.seqAmt", { 724, 352, 76, 62 });
    knob (ids::seqRes, "k.seqRes", { 802, 352, 78, 62 });

    // envelope
    knob (ids::envAttack, "k.envAttack", { 16, 450, 66, 126 });
    knob (ids::envRelease, "k.envRelease", { 84, 450, 66, 126 });
    knob (ids::envSens, "k.envSens", { 152, 450, 66, 126 });
    knob (ids::envAmt, "k.envAmt", { 220, 450, 66, 126 });
    knob (ids::envRes, "k.envRes", { 288, 450, 66, 126 });

    // delay
    toggle (ids::delayOn, "s.delayOn", { 376, 450, 104, 22 });
    toggle (ids::delaySync, "s.delaySync", { 376, 476, 104, 22 });
    choice (ids::delayDiv, "c.delayDiv", { 376, 498, 104, 40 });
    choice (ids::route, "c.route", { 376, 540, 104, 38 });
    knob (ids::delayTime, "k.delayTime", { 488, 450, 66, 126 });
    knob (ids::delayFeedback, "k.delayFeedback", { 556, 450, 66, 126 });
    knob (ids::delayMix, "k.delayMix", { 624, 450, 66, 126 });

    // utility
    knob (ids::hpfL, "k.hpf", { 712, 450, 84, 64 });
    knob (ids::lpfL, "k.lpf", { 800, 450, 84, 64 });
    knob (ids::mix, "k.mix", { 712, 516, 84, 60 });
    knob (ids::outGain, "k.outGain", { 800, 516, 84, 60 });

    syncSteps();
    finishSetup();
    startTimerHz (20);
}

FilterEditor::~FilterEditor()
{
    stopTimer();
}

gui::OfxKnob& FilterEditor::knob (const char* id, const char* key, juce::Rectangle<int> r)
{
    auto k = std::make_unique<gui::OfxKnob> (proc.getState(), id, key, accent);
    auto& ref = *k;
    content.addAndMakeVisible (ref);
    ref.setBounds (r);
    owned.push_back (std::move (k));
    return ref;
}

gui::OfxChoice& FilterEditor::choice (const char* id, const char* key, juce::Rectangle<int> r)
{
    auto c = std::make_unique<gui::OfxChoice> (proc.getState(), id, key);
    auto& ref = *c;
    content.addAndMakeVisible (ref);
    ref.setBounds (r);
    owned.push_back (std::move (c));
    return ref;
}

gui::OfxToggle& FilterEditor::toggle (const char* id, const char* key, juce::Rectangle<int> r)
{
    auto t = std::make_unique<gui::OfxToggle> (proc.getState(), id, key, accent);
    auto& ref = *t;
    content.addAndMakeVisible (ref);
    ref.setBounds (r);
    owned.push_back (std::move (t));
    return ref;
}

void FilterEditor::syncSteps()
{
    seqView.setNumSteps ((int) std::lround (proc.getState().getRawParameterValue (ids::seqSteps)->load()));
    for (int i = 0; i < 16; ++i)
        seqView.setStepValue (i, proc.getState().getRawParameterValue (ids::step[i])->load());
    seqView.setCurrentStep (proc.getCurrentStep());
}

void FilterEditor::timerCallback()
{
    if (! draggingSeq)
        syncSteps();
    else
        seqView.setCurrentStep (proc.getCurrentStep());
    curve.repaint();
}
} // namespace ofx::filter
