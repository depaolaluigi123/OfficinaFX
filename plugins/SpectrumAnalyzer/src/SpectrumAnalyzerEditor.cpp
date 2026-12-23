#include "SpectrumAnalyzerEditor.h"

#include "SpectrumAnalyzerIds.h"

namespace ofx::spectrumanalyzer
{
using namespace gui::theme;

void PositionView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float R = std::min (b.getWidth() * 0.5f - 24.0f, b.getHeight() - 44.0f);
    const juce::Point<float> c (b.getCentreX(), b.getBottom() - 26.0f);
    g.setColour (border);
    for (float db : { -60.0f, -40.0f, -20.0f, 0.0f })
    {
        const float r = R * (db + 80.0f) / 80.0f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (arc, juce::PathStrokeType (1.0f));
    }
    for (int k = -2; k <= 2; ++k)
    {
        const float a = (float) k * juce::MathConstants<float>::halfPi * 0.5f;
        g.drawLine (c.x, c.y, c.x + R * std::sin (a), c.y - R * std::cos (a), 1.0f);
    }
    g.setColour (textDim);
    g.setFont (11.0f);
    g.drawText (ofx::tr ("t.hint"), (int) (c.x - R - 20), (int) c.y + 4, 80, 16, juce::Justification::centredLeft);
    g.drawText (ofx::tr ("t.hintR"), (int) (c.x + R - 60), (int) c.y + 4, 80, 16, juce::Justification::centredRight);
    g.drawText (ofx::tr ("t.center"), (int) c.x - 40, (int) (c.y - R - 18), 80, 16, juce::Justification::centred);

    juce::Path line;
    bool first = true;
    for (const auto& band : bands)
    {
        if (band.levelDb < -79.0f)
            continue;
        const float r = R * juce::jlimit (0.0f, 1.0f, (band.levelDb + 80.0f) / 80.0f);
        const float a = band.position * juce::MathConstants<float>::halfPi;
        const juce::Point<float> p (c.x + r * std::sin (a), c.y - r * std::cos (a));
        first ? line.startNewSubPath (p) : line.lineTo (p);
        first = false;
    }
    g.setColour (copper.withAlpha (0.35f));
    g.strokePath (line, juce::PathStrokeType (1.0f));
    for (const auto& band : bands)
    {
        if (band.levelDb < -79.0f)
            continue;
        const float r = R * juce::jlimit (0.0f, 1.0f, (band.levelDb + 80.0f) / 80.0f);
        const float a = band.position * juce::MathConstants<float>::halfPi;
        const float hue = juce::jlimit (0.0f, 1.0f, std::log2 (band.hz / 25.0f) / 10.0f);
        g.setColour (juce::Colour::fromHSV (0.02f + 0.55f * hue, 0.6f, 0.95f, 1.0f));
        g.fillEllipse (c.x + r * std::sin (a) - 4.0f, c.y - r * std::cos (a) - 4.0f, 8.0f, 8.0f);
    }
}

SpectrumAnalyzerEditor::SpectrumAnalyzerEditor (SpectrumAnalyzerProcessor& p)
    : OfxEditorBase (p, 700, 450),
      proc (p),
      header (p.getState(), p.getPresets(), "Spectrum Analyzer", copper),
      tabs ({ "tab.spectrum", "tab.position", "tab.meters" }, copper),
      spectrum (copper),
      displayPanel ("panel.display", copper),
      bandsChoice (p.getState(), ids::bands, "c.bands"),
      detectorChoice (p.getState(), ids::detector, "c.detector"),
      weightingChoice (p.getState(), ids::weighting, "c.weighting"),
      sourceChoice (p.getState(), ids::source, "c.source"),
      responseChoice (p.getState(), ids::response, "c.response"),
      resolutionChoice (p.getState(), ids::resolution, "c.resolution"),
      holdToggle (p.getState(), ids::hold, "t.hold", copper),
      freezeToggle (p.getState(), ids::freeze, "t.freeze", copper),
      positionPanel ("panel.position", copper),
      gonioPanel ("panel.gonio", copper),
      gonio (copper),
      levelsPanel ("panel.levels", copper),
      peakMeter (gui::OfxMeter::Kind::Level, 2, "m.peak"),
      rmsMeter (gui::OfxMeter::Kind::Level, 2, "m.rms"),
      tpMeter (gui::OfxMeter::Kind::Level, 2, "m.tp")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 700, 40);
    content.addAndMakeVisible (tabs);
    tabs.setBounds (8, 46, 330, 28);
    tabs.onChange = [this] (int idx)
    {
        if (auto* prm = proc.getState().getParameter (ids::view))
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) idx));
        showPage (idx);
    };

    // spectrum page
    content.addAndMakeVisible (spectrum);
    spectrum.setBounds (8, 80, 684, 262);
    spectrum.setDbRange (-100.0f, 6.0f);
    content.addAndMakeVisible (displayPanel);
    displayPanel.setBounds (8, 348, 684, 98);
    int x = 20;
    for (gui::OfxChoice* c : { &bandsChoice, &detectorChoice, &weightingChoice, &sourceChoice, &responseChoice, &resolutionChoice })
    {
        content.addAndMakeVisible (c);
        c->setBounds (x, 372, 104, 48);
        x += 112;
    }
    content.addAndMakeVisible (holdToggle);
    holdToggle.setBounds (20, 422, 110, 24);
    content.addAndMakeVisible (freezeToggle);
    freezeToggle.setBounds (140, 422, 110, 24);
    content.addAndMakeVisible (clearButton);
    clearButton.setBounds (260, 422, 120, 24);
    clearButton.onClick = [this] { proc.resetAnalysers(); };

    // position page
    content.addAndMakeVisible (positionPanel);
    positionPanel.setBounds (8, 80, 400, 366);
    content.addAndMakeVisible (positionView);
    positionView.setBounds (16, 104, 384, 336);
    content.addAndMakeVisible (gonioPanel);
    gonioPanel.setBounds (416, 80, 276, 366);
    content.addAndMakeVisible (gonio);
    gonio.setBounds (426, 106, 256, 256);
    content.addAndMakeVisible (corrBar);
    corrBar.setBounds (426, 380, 256, 54);

    // meters page
    content.addAndMakeVisible (levelsPanel);
    levelsPanel.setBounds (8, 80, 684, 366);
    int mx = 50;
    for (gui::OfxMeter* m : { &peakMeter, &rmsMeter, &tpMeter })
    {
        content.addAndMakeVisible (m);
        m->setBounds (mx, 108, 100, 322);
        mx += 130;
    }
    content.addAndMakeVisible (corrBar2);
    corrBar2.setBounds (440, 112, 236, 54);
    content.addAndMakeVisible (readout);
    readout.setBounds (440, 186, 236, 240);
    readout.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
    readout.setColour (juce::Label::textColourId, text);
    readout.setJustificationType (juce::Justification::topLeft);

    finishSetup();
    tabs.setSelected ((int) p.getState().getRawParameterValue (ids::view)->load());
    showPage (tabs.getSelected());
    proc.discardPending();
    timerCallback();
    startTimerHz (30);
}

SpectrumAnalyzerEditor::~SpectrumAnalyzerEditor()
{
    stopTimer();
}

void SpectrumAnalyzerEditor::showPage (int pg)
{
    page = pg;
    const bool s = pg == 0, po = pg == 1, m = pg == 2;
    for (juce::Component* c : { (juce::Component*) &spectrum, (juce::Component*) &displayPanel, (juce::Component*) &bandsChoice,
                                (juce::Component*) &detectorChoice, (juce::Component*) &weightingChoice, (juce::Component*) &sourceChoice,
                                (juce::Component*) &responseChoice, (juce::Component*) &resolutionChoice, (juce::Component*) &holdToggle,
                                (juce::Component*) &freezeToggle, (juce::Component*) &clearButton })
        c->setVisible (s);
    for (juce::Component* c : { (juce::Component*) &positionPanel, (juce::Component*) &positionView, (juce::Component*) &gonioPanel,
                                (juce::Component*) &gonio, (juce::Component*) &corrBar })
        c->setVisible (po);
    for (juce::Component* c : { (juce::Component*) &levelsPanel, (juce::Component*) &peakMeter, (juce::Component*) &rmsMeter,
                                (juce::Component*) &tpMeter, (juce::Component*) &corrBar2, (juce::Component*) &readout })
        c->setVisible (m);
}

void SpectrumAnalyzerEditor::updateSpectrum()
{
    auto& st = proc.getState();
    const int bands = (int) st.getRawParameterValue (ids::bands)->load();
    const int weighting = (int) st.getRawParameterValue (ids::weighting)->load();
    const int source = (int) st.getRawParameterValue (ids::source)->load();
    const bool hold = st.getRawParameterValue (ids::hold)->load() > 0.5f;
    const int idx = source == kSrcRight ? 1 : source == kSrcMid ? 2 : source == kSrcSide ? 3 : 0;
    const auto& a = proc.getAnalyser (idx);
    const int nb = a.getNumBins();
    buildDisplay (a.getSpectrumDb(), a.getSampleRate(), bands, weighting, dispA, scratch);
    spectrum.setSpectrum (gui::SpectrumView::Post, dispA.data(), nb, a.getSampleRate());
    if (source == kSrcStereo)
    {
        buildDisplay (proc.getAnalyser (1).getSpectrumDb(), a.getSampleRate(), bands, weighting, dispB, scratch);
        spectrum.setSpectrum (gui::SpectrumView::Pre, dispB.data(), nb, a.getSampleRate());
    }
    else
        spectrum.clearLayer (gui::SpectrumView::Pre);
    if (hold)
    {
        buildDisplay (a.getPeakHoldDb(), a.getSampleRate(), bands, weighting, dispHold, scratch);
        spectrum.setSpectrum (gui::SpectrumView::PeakHold, dispHold.data(), nb, a.getSampleRate());
    }
    else
        spectrum.clearLayer (gui::SpectrumView::PeakHold);
    spectrum.repaint();
}

void SpectrumAnalyzerEditor::timerCallback()
{
    auto& st = proc.getState();
    const int viewParam = (int) st.getRawParameterValue (ids::view)->load();
    if (viewParam != tabs.getSelected())
    {
        tabs.setSelected (viewParam);
        showPage (viewParam);
    }
    proc.configureAnalysers();
    clearButton.setButtonText (ofx::tr ("b.clear"));

    float l[1024], r[1024];
    for (;;)
    {
        const int n = proc.drainFifo (l, r, 1024);
        if (n == 0)
            break;
        if (page != 2)
            proc.feedAnalysers (l, r, n);
        if (page == 1)
            gonio.pushSamples (l, r, n);
    }
    if (page != 2)
        proc.updateAnalysers();

    if (page == 0)
    {
        if (st.getRawParameterValue (ids::freeze)->load() < 0.5f)
            updateSpectrum();
    }
    else if (page == 1)
    {
        computePositions (proc.getAnalyser (0), proc.getAnalyser (1), positions);
        positionView.setBands (positions);
        gonio.refresh();
        corrBar.setValue (proc.takeMeters().correlation);
    }
    else
    {
        const auto m = proc.takeMeters();
        const float dt = 1.0f / 30.0f;
        holdL = std::max (m.peakL, holdL - 20.0f * dt);
        holdR = std::max (m.peakR, holdR - 20.0f * dt);
        tpHoldL = std::max (m.truePeakL, tpHoldL - 20.0f * dt);
        tpHoldR = std::max (m.truePeakR, tpHoldR - 20.0f * dt);
        peakMeter.setValue (0, juce::jmax (-100.0f, holdL));
        peakMeter.setValue (1, juce::jmax (-100.0f, holdR));
        rmsMeter.setValue (0, juce::jmax (-100.0f, m.rmsL));
        rmsMeter.setValue (1, juce::jmax (-100.0f, m.rmsR));
        tpMeter.setValue (0, juce::jmax (-100.0f, tpHoldL));
        tpMeter.setValue (1, juce::jmax (-100.0f, tpHoldR));
        corrBar2.setValue (m.correlation);
        auto f = [] (float v) { return v <= -99.0f ? juce::String ("-inf") : juce::String (v, 1); };
        readout.setText (ofx::tr ("t.peak") + "  " + ofx::tr ("t.left") + " " + f (holdL) + "  " + ofx::tr ("t.right") + " " + f (holdR) + " dB\n"
                             + ofx::tr ("t.rms") + "   " + ofx::tr ("t.left") + " " + f (m.rmsL) + "  " + ofx::tr ("t.right") + " " + f (m.rmsR) + " dB\n"
                             + ofx::tr ("gui.truePeak") + "  " + f (tpHoldL) + " / " + f (tpHoldR) + " dB\n"
                             + ofx::tr ("gui.corr") + "  " + juce::String (m.correlation, 2) + "\n"
                             + ofx::tr ("t.balance") + "  " + juce::String (m.balance, 2),
                         juce::dontSendNotification);
    }
}
} // namespace ofx::spectrumanalyzer
