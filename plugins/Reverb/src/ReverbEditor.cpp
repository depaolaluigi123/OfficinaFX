#include "ReverbEditor.h"

#include "ReverbIds.h"

namespace ofx::reverb
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff6fa8dc };
}

ReverbEditor::ReverbEditor (ReverbProcessor& p)
    : OfxEditorBase (p, 1100, 842),
      proc (p),
      header (p.getState(), p.getPresets(), "Reverb", kAccent),
      reverbPanel ("panel.reverb", kAccent),
      erPanel ("panel.early", kAccent),
      tailPanel ("panel.tail", kAccent),
      colourPanel ("panel.colour", kAccent),
      eqPanel ("panel.eq", kAccent),
      dynPanel ("panel.dynamics", kAccent),
      mixPanel ("panel.mix", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      dynMeter (OfxMeter::Kind::Reduction, 1, "m.dyn", sage),
      decayView (p.getState()),
      timeline (p.getState())
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1100, 40);

    reverbPanel.setBounds (8, 48, 552, 206);
    erPanel.setBounds (568, 48, 524, 206);
    tailPanel.setBounds (8, 262, 552, 232);
    colourPanel.setBounds (568, 262, 524, 232);
    eqPanel.setBounds (8, 502, 740, 212);
    dynPanel.setBounds (756, 502, 336, 212);
    mixPanel.setBounds (8, 722, 1084, 112);
    for (auto* c : { &reverbPanel, &erPanel, &tailPanel, &colourPanel, &eqPanel, &dynPanel, &mixPanel })
        content.addAndMakeVisible (*c);

    auto add = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h) -> juce::Component*
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
        return controls.back().get();
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, int w = 76, int h = 86)
    {
        return add (std::make_unique<OfxKnob> (st, id, key, kAccent), x, y, w, h);
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w = 80)
    {
        return add (std::make_unique<OfxToggle> (st, id, key, kAccent), x, y, w, 20);
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        return add (std::make_unique<OfxChoice> (st, id, key), x, y, w, 34);
    };

    // ---- reverb
    choice (ids::algorithm, "c.algorithm", 16, 72, 124);
    plateControls[0] = choice (ids::plateType, "c.plateType", 148, 72, 96);
    choice (ids::preDelaySync, "c.preDelaySync", 252, 72, 112);
    toggle (ids::freeze, "t.freeze", 380, 82, 84);
    const char* rv[] = { ids::preDelay, ids::size, ids::decay, ids::buildup, ids::diffusion, ids::density, ids::damper };
    const char* rvKeys[] = { "k.preDelay", "k.size", "k.decay", "k.buildup", "k.diffusion", "k.density", "k.damper" };
    for (int i = 0; i < 7; ++i)
    {
        auto* k = knob (rv[i], rvKeys[i], 16 + 76 * i, 116);
        if (i == 6)
            plateControls[1] = k;
    }

    // ---- early reflections
    choice (ids::erModel, "c.erModel", 576, 72, 124);
    const char* er[] = { ids::earlyLevel, ids::distance, ids::roomSize, ids::roomVariation, ids::erAbsorb, ids::erLowCut };
    const char* erKeys[] = { "k.earlyLevel", "k.distance", "k.roomSize", "k.roomVariation", "k.erAbsorb", "k.erLowCut" };
    for (int i = 0; i < 6; ++i)
        knob (er[i], erKeys[i], 576 + 76 * i, 116);

    // ---- tail and damping
    const char* tl[] = { ids::tailLevel, ids::lowRatio, ids::lowFreq, ids::highRatio, ids::highFreq, ids::modRate, ids::modDepth };
    const char* tlKeys[] = { "k.tailLevel", "k.lowRatio", "k.lowFreq", "k.highRatio", "k.highFreq", "k.modRate", "k.modDepth" };
    for (int i = 0; i < 7; ++i)
        knob (tl[i], tlKeys[i], 16 + 76 * i, 286);
    content.addAndMakeVisible (decayView);
    decayView.setBounds (16, 378, 536, 108);

    // ---- stereo and colour
    const char* cl[] = { ids::width, ids::decorrelation, ids::drive, ids::analog };
    const char* clKeys[] = { "k.width", "k.decorrelation", "k.drive", "k.analog" };
    for (int i = 0; i < 4; ++i)
        knob (cl[i], clKeys[i], 576 + 76 * i, 286);
    content.addAndMakeVisible (timeline);
    timeline.setBounds (576, 378, 508, 108);

    // ---- output EQ
    content.addAndMakeVisible (eqView);
    eqView.setBounds (16, 526, 350, 180);
    eqView.setSampleRate (48000.0);
    eqView.setDbRange (-18.0f, 18.0f);
    eqView.setFrequencyRange (30.0, 20000.0);
    eqView.onBandChanged = [this] (int i, const EqBand& b) { eqBandChanged (i, b); };
    eqView.onGesture = [this] (int band, bool begin)
    {
        eqDragging = begin;
        static const char* const sets[4][3] = { { ids::eqLsFreq, ids::eqLsGain, nullptr },
                                                { ids::eqLbFreq, ids::eqLbGain, ids::eqLbQ },
                                                { ids::eqHbFreq, ids::eqHbGain, ids::eqHbQ },
                                                { ids::eqHsFreq, ids::eqHsGain, nullptr } };
        for (const char* id : sets[juce::jlimit (0, 3, band)])
            if (id != nullptr)
                if (auto* prm = proc.getState().getParameter (id))
                {
                    if (begin)
                        prm->beginChangeGesture();
                    else
                        prm->endChangeGesture();
                }
    };
    const char* eqA[] = { ids::eqLsFreq, ids::eqLsGain, ids::eqLbFreq, ids::eqLbGain, ids::eqLbQ };
    const char* eqAKeys[] = { "k.lsFreq", "k.lsGain", "k.lbFreq", "k.lbGain", "k.lbQ" };
    const char* eqB[] = { ids::eqHbFreq, ids::eqHbGain, ids::eqHbQ, ids::eqHsFreq, ids::eqHsGain };
    const char* eqBKeys[] = { "k.hbFreq", "k.hbGain", "k.hbQ", "k.hsFreq", "k.hsGain" };
    for (int i = 0; i < 5; ++i)
    {
        knob (eqA[i], eqAKeys[i], 376 + 72 * i, 526, 72);
        knob (eqB[i], eqBKeys[i], 376 + 72 * i, 620, 72);
    }

    // ---- dynamics
    choice (ids::dynMode, "c.dynMode", 764, 526, 110);
    knob (ids::dynThr, "k.dynThr", 764, 574);
    knob (ids::dynRange, "k.dynRange", 840, 574);
    knob (ids::dynRecovery, "k.dynRecovery", 916, 574);
    content.addAndMakeVisible (dynMeter);
    dynMeter.setBounds (1000, 530, 30, 172);

    // ---- mix
    knob (ids::inLowCut, "k.inLowCut", 16, 746);
    knob (ids::inHighCut, "k.inHighCut", 96, 746);
    knob (ids::wetDry, "k.wetDry", 220, 746);
    knob (ids::dry, "k.dry", 300, 746);
    knob (ids::wet, "k.wet", 380, 746);
    toggle (ids::wetOnly, "t.wetOnly", 470, 776, 100);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (932, 730, 40, 96);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (1020, 730, 40, 96);

    finishSetup();
    syncEqFromParameters();
    updateVisibility();
    startTimerHz (30);
}

ReverbEditor::~ReverbEditor()
{
    stopTimer();
}

void ReverbEditor::setParam (const char* id, float realValue)
{
    if (auto* prm = proc.getState().getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (realValue));
}

void ReverbEditor::eqBandChanged (int band, const EqBand& b)
{
    switch (band)
    {
        case 0: setParam (ids::eqLsFreq, b.frequency); setParam (ids::eqLsGain, b.gainDb); break;
        case 1: setParam (ids::eqLbFreq, b.frequency); setParam (ids::eqLbGain, b.gainDb); setParam (ids::eqLbQ, b.q); break;
        case 2: setParam (ids::eqHbFreq, b.frequency); setParam (ids::eqHbGain, b.gainDb); setParam (ids::eqHbQ, b.q); break;
        default: setParam (ids::eqHsFreq, b.frequency); setParam (ids::eqHsGain, b.gainDb); break;
    }
}

void ReverbEditor::syncEqFromParameters()
{
    auto& st = proc.getState();
    auto v = [&st] (const char* id) { return st.getRawParameterValue (id)->load(); };
    using T = dsp::BiquadType;
    std::vector<EqBand> bands (4);
    bands[0] = { T::LowShelf, v (ids::eqLsFreq), v (ids::eqLsGain), 0.7071f, 1, true, copper };
    bands[1] = { T::Peak, v (ids::eqLbFreq), v (ids::eqLbGain), v (ids::eqLbQ), 1, true, sage };
    bands[2] = { T::Peak, v (ids::eqHbFreq), v (ids::eqHbGain), v (ids::eqHbQ), 1, true, juce::Colour (0xff6fa8dc) };
    bands[3] = { T::HighShelf, v (ids::eqHsFreq), v (ids::eqHsGain), 0.7071f, 1, true, juce::Colour (0xffc58fd9) };
    eqView.setBands (bands);
}

void ReverbEditor::updateVisibility()
{
    const int algo = (int) proc.getState().getRawParameterValue (ids::algorithm)->load();
    const bool plate = algo == kPlate;
    const bool damp = algo == kPlate || algo == kSpring;
    if (plateControls[0] != nullptr)
        plateControls[0]->setEnabled (plate);
    if (plateControls[1] != nullptr)
        plateControls[1]->setEnabled (damp);
    if (plateControls[0] != nullptr)
        plateControls[0]->setAlpha (plate ? 1.0f : 0.35f);
    if (plateControls[1] != nullptr)
        plateControls[1]->setAlpha (damp ? 1.0f : 0.35f);
}

void ReverbEditor::refresh()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    inMeter.setValue (0, level (kMeterInL));
    inMeter.setValue (1, level (kMeterInR));
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
    dynMeter.setValue (0, juce::jmax (0.0f, m.take (kMeterDyn)));
    if (! eqDragging)
        syncEqFromParameters();
    updateVisibility();
    decayView.repaint();
    timeline.repaint();
}
} // namespace ofx::reverb
