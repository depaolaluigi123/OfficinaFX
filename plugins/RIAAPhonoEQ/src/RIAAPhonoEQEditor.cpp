#include "RIAAPhonoEQEditor.h"

#include "RIAAPhonoEQIds.h"

namespace ofx::riaaphonoeq
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffc9a24a };
}

void RiaaCurveView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (background);
    g.fillRoundedRectangle (r, 4.0f);
    auto plot = r.reduced (26.0f, 14.0f);

    const auto xOf = [&] (double hz) { return plot.getX() + plot.getWidth() * (float) (std::log10 (hz / 20.0) / 3.0); };
    const auto yOf = [&] (double db) { return plot.getBottom() - plot.getHeight() * (float) ((db + 24.0) / 48.0); };

    g.setFont (juce::Font (9.0f));
    for (double db = -24.0; db <= 24.0; db += 12.0)
    {
        g.setColour (db == 0.0 ? textDim : border);
        g.drawHorizontalLine ((int) yOf (db), plot.getX(), plot.getRight());
        g.setColour (textDim);
        g.drawText (juce::String ((int) db), (int) r.getX(), (int) yOf (db) - 6, 24, 12, juce::Justification::centredRight, false);
    }
    for (double hz : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        g.setColour (border);
        g.drawVerticalLine ((int) xOf (hz), plot.getY(), plot.getBottom());
        g.setColour (textDim);
        const auto label = hz >= 1000.0 ? juce::String ((int) (hz / 1000.0)) + "k" : juce::String ((int) hz);
        g.drawText (label, (int) xOf (hz) - 16, (int) plot.getBottom() + 1, 32, 12, juce::Justification::centred, false);
    }

    auto& st = proc.getState();
    const int mode = (int) st.getRawParameterValue (ids::mode)->load();
    const int curve = (int) st.getRawParameterValue (ids::curve)->load();
    const double gainDb = st.getRawParameterValue (ids::gain)->load();

    juce::Path path;
    for (int i = 0; i <= 200; ++i)
    {
        const double hz = 20.0 * std::pow (1000.0, (double) i / 200.0);
        const double db = std::clamp (proc.getCurveDb (mode, curve, hz) + gainDb, -24.0, 24.0);
        const float x = xOf (hz), y = yOf (db);
        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }
    g.setColour (kAccent);
    g.strokePath (path, juce::PathStrokeType (2.0f));
}

RiaaEditor::RiaaEditor (RiaaProcessor& p)
    : OfxEditorBase (p, 780, 300),
      proc (p),
      header (p.getState(), p.getPresets(), "RIAA Phono EQ", kAccent),
      eqPanel ("panel.eq", kAccent),
      responsePanel ("panel.response", kAccent),
      modeChoice (p.getState(), ids::mode, "c.mode"),
      curveChoice (p.getState(), ids::curve, "c.curve"),
      gainKnob (p.getState(), ids::gain, "k.gain", kAccent),
      curveView (p),
      inMeter (gui::OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 780, 40);
    eqPanel.setBounds (8, 48, 190, 244);
    responsePanel.setBounds (206, 48, 486, 244);
    content.addAndMakeVisible (eqPanel);
    content.addAndMakeVisible (responsePanel);
    content.addAndMakeVisible (modeChoice);
    modeChoice.setBounds (20, 78, 166, 34);
    content.addAndMakeVisible (curveChoice);
    curveChoice.setBounds (20, 122, 166, 34);
    content.addAndMakeVisible (gainKnob);
    gainKnob.setBounds (52, 170, 100, 110);
    content.addAndMakeVisible (curveView);
    curveView.setBounds (214, 74, 470, 210);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (700, 52, 32, 236);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (740, 52, 32, 236);

    finishSetup();
    startTimerHz (30);
}

RiaaEditor::~RiaaEditor()
{
    stopTimer();
}

void RiaaEditor::timerCallback()
{
    auto& m = proc.getMeters();
    inMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    inMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    outMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    outMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    curveView.repaint();
}
} // namespace ofx::riaaphonoeq
