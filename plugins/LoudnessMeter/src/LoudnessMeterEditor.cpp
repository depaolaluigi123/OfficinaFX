#include "LoudnessMeterEditor.h"

#include "LoudnessMeterIds.h"

namespace ofx::loudnessmeter
{
using namespace gui::theme;

void HistoryView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 4.0f);
    const auto plot = r.reduced (34.0f, 8.0f).withTrimmedBottom (4.0f);
    auto yOf = [&] (float lufs) { return plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, (lufs - scaleLo) / (scaleHi - scaleLo)); };

    g.setColour (meterMid.withAlpha (0.10f));
    g.fillRect (juce::Rectangle<float> (plot.getX(), yOf (wMax), plot.getWidth(), std::max (1.0f, yOf (wMin) - yOf (wMax))));
    g.setFont (10.0f);
    const float step = (scaleHi - scaleLo) > 30.0f ? 6.0f : 3.0f;
    for (float v = std::ceil (scaleLo / step) * step; v <= scaleHi; v += step)
    {
        g.setColour (border);
        g.drawHorizontalLine ((int) yOf (v), plot.getX(), plot.getRight());
        g.setColour (textDim);
        g.drawText (juce::String ((int) v), (int) r.getX() + 2, (int) yOf (v) - 7, 30, 14, juce::Justification::centredRight);
    }
    g.setColour (copper.withAlpha (0.8f));
    const float ty = yOf (tgt);
    for (float x = plot.getX(); x < plot.getRight(); x += 8.0f)
        g.drawHorizontalLine ((int) ty, x, std::min (x + 4.0f, plot.getRight()));

    auto draw = [&] (const std::vector<float>& v, juce::Colour c)
    {
        if (v.size() < 2)
            return;
        juce::Path p;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (v.size() - 1);
            const float y = yOf (std::max (v[i], scaleLo));
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (1.5f));
    };
    draw (mom, sage.withAlpha (0.7f));
    draw (sho, copper);
}

LoudnessMeterEditor::LoudnessMeterEditor (LoudnessMeterProcessor& p)
    : OfxEditorBase (p, 760, 560),
      proc (p),
      header (p.getState(), p.getPresets(), "Loudness Meter", copper),
      display (copper),
      historyPanel ("panel.history", copper),
      bars (gui::OfxMeter::Kind::Level, 2, "m.ppm"),
      targetPanel ("panel.target", copper),
      rangePanel ("panel.range", copper),
      optionsPanel ("panel.options", copper),
      presetChoice (p.getState(), ids::preset, "c.preset"),
      scaleChoice (p.getState(), ids::momentaryScale, "c.scale"),
      channelsChoice (p.getState(), ids::channels, "c.channels"),
      integrationChoice (p.getState(), ids::integration, "c.integration"),
      meterModeChoice (p.getState(), ids::meterMode, "c.meterMode"),
      targetKnob (p.getState(), ids::target, "k.target", copper),
      tpKnob (p.getState(), ids::truePeakMax, "k.truePeakMax", copper),
      gainKnob (p.getState(), ids::inputGain, "k.inputGain", copper),
      shortMaxKnob (p.getState(), ids::shortMax, "k.shortMax", copper),
      shortMinKnob (p.getState(), ids::shortMin, "k.shortMin", copper),
      hpKnob (p.getState(), ids::hpFreq, "k.hpFreq", copper),
      lpKnob (p.getState(), ids::lpFreq, "k.lpFreq", copper),
      followToggle (p.getState(), ids::followTransport, "t.follow", copper),
      limiterToggle (p.getState(), ids::truePeakLimiter, "t.limiter", copper),
      hpToggle (p.getState(), ids::hpOn, "t.hp", copper),
      lpToggle (p.getState(), ids::lpOn, "t.lp", copper)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 760, 40);
    content.addAndMakeVisible (display);
    display.setBounds (8, 48, 300, 200);
    display.onReset = [this] { proc.requestReset(); };
    content.addAndMakeVisible (historyPanel);
    historyPanel.setBounds (316, 48, 330, 200);
    content.addAndMakeVisible (history);
    history.setBounds (322, 74, 318, 168);
    content.addAndMakeVisible (bars);
    bars.setBounds (654, 48, 98, 170);
    content.addAndMakeVisible (overLabel);
    overLabel.setBounds (654, 222, 98, 26);
    overLabel.setJustificationType (juce::Justification::centred);
    overLabel.setColour (juce::Label::textColourId, text);
    overLabel.setFont (juce::Font (12.0f));

    for (juce::Component* c : { (juce::Component*) &targetPanel, (juce::Component*) &rangePanel, (juce::Component*) &optionsPanel })
        content.addAndMakeVisible (c);
    targetPanel.setBounds (8, 256, 372, 142);
    rangePanel.setBounds (388, 256, 364, 142);
    optionsPanel.setBounds (8, 406, 744, 146);

    auto add = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    add (presetChoice, 18, 292, 104, 48);
    add (targetKnob, 130, 280, 74, 104);
    add (tpKnob, 208, 280, 74, 104);
    add (gainKnob, 286, 280, 74, 104);
    add (shortMaxKnob, 400, 280, 80, 104);
    add (shortMinKnob, 486, 280, 80, 104);
    add (scaleChoice, 580, 282, 160, 48);
    add (channelsChoice, 580, 336, 160, 48);
    add (integrationChoice, 18, 436, 120, 48);
    add (meterModeChoice, 18, 490, 120, 48);
    add (followToggle, 160, 442, 170, 28);
    add (limiterToggle, 160, 490, 170, 28);
    add (hpToggle, 360, 442, 170, 28);
    add (lpToggle, 360, 490, 170, 28);
    add (hpKnob, 560, 428, 80, 104);
    add (lpKnob, 650, 428, 80, 104);

    finishSetup();
    timerCallback();
    startTimerHz (20);
}

LoudnessMeterEditor::~LoudnessMeterEditor()
{
    stopTimer();
}

void LoudnessMeterEditor::setParam (const char* id, float v)
{
    if (auto* prm = proc.getState().getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

void LoudnessMeterEditor::timerCallback()
{
    auto& st = proc.getState();
    // choosing a standard loads its target and ceiling (the user then edits freely; editing a knob does not change the standard)
    const int preset = (int) st.getRawParameterValue (ids::preset)->load();
    if (preset != lastPreset)
    {
        if (lastPreset >= 0 && preset < kCustom)
        {
            const auto& s = kStandards[preset];
            setParam (ids::target, s.target);
            setParam (ids::truePeakMax, s.truePeak);
            setParam (ids::shortMax, s.target + 3.0f);
            setParam (ids::shortMin, s.target - 3.0f);
        }
        lastPreset = preset;
    }
    const float target = st.getRawParameterValue (ids::target)->load();
    const auto v = proc.getValues();
    display.setTarget (target);
    display.setValues ({ v.momentary, v.shortTerm, v.integrated, v.range, v.truePeakDb });
    bars.setValue (0, juce::jmax (-100.0f, v.barL));
    bars.setValue (1, juce::jmax (-100.0f, v.barR));
    overLabel.setText (ofx::tr ("t.over") + ": " + juce::String (v.overs), juce::dontSendNotification);

    const bool wide = (int) st.getRawParameterValue (ids::momentaryScale)->load() == 1;
    proc.copyHistory (histM, histS);
    history.setData (histM, histS, target, target - (wide ? 36.0f : 18.0f), target + (wide ? 18.0f : 9.0f),
                     st.getRawParameterValue (ids::shortMin)->load(), st.getRawParameterValue (ids::shortMax)->load());
}
} // namespace ofx::loudnessmeter
