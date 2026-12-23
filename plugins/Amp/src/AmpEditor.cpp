#include "AmpEditor.h"

#include "AmpIds.h"

namespace ofx::amp
{
namespace
{
    const juce::Colour kAccent { 0xffc9694a }; // copper red
}

// ------------------------------------------------------------------------------------------ MicView
MicView::MicView (juce::AudioProcessorValueTreeState& state)
    : posParam (state.getParameter (ids::micPosition)), distParam (state.getParameter (ids::micDistance))
{
    posAttachment = std::make_unique<juce::ParameterAttachment> (*posParam, [this] (float v) { pos = posParam->convertTo0to1 (v); repaint(); });
    distAttachment = std::make_unique<juce::ParameterAttachment> (*distParam, [this] (float v) { dist = distParam->convertTo0to1 (v); repaint(); });
    posAttachment->sendInitialUpdate();
    distAttachment->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<float> MicView::getPadArea() const
{
    return getLocalBounds().toFloat().reduced (6.0f, 6.0f);
}

juce::Point<float> MicView::getMicPosition() const
{
    const auto a = getPadArea();
    const float r = a.getHeight() * 0.5f;
    const float cx = a.getX() + r + 6.0f;
    const float x0 = cx;                                    // centre of the cone
    const float x1 = cx + r;                                // edge of the cone
    return { x0 + pos * (x1 - x0), a.getBottom() - 8.0f - dist * (a.getHeight() - 22.0f) };
}

void MicView::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);

    const auto a = getPadArea();
    const float r = a.getHeight() * 0.5f;
    const juce::Point<float> centre (a.getX() + r + 6.0f, a.getCentreY());

    // speaker: baffle, surround, cone, dust cap
    g.setColour (panelRaised);
    g.fillRoundedRectangle (juce::Rectangle<float> (2.0f * r + 12.0f, a.getHeight()).withPosition (a.getX(), a.getY()), 6.0f);
    for (int i = 0; i < 4; ++i)
    {
        const float rr = r * (0.92f - 0.2f * (float) i);
        g.setColour (i == 0 ? border.brighter (0.2f) : border.withAlpha (0.9f - 0.15f * (float) i));
        g.drawEllipse (centre.x - rr, centre.y - rr, 2.0f * rr, 2.0f * rr, i == 0 ? 2.0f : 1.0f);
    }
    g.setColour (panel.darker (0.4f));
    g.fillEllipse (centre.x - r * 0.2f, centre.y - r * 0.2f, r * 0.4f, r * 0.4f);

    // axis hints
    g.setColour (textDim.withAlpha (0.8f));
    g.setFont (juce::Font (9.0f));
    g.drawText (tr ("cab.micHint"), getLocalBounds().withLeft ((int) (centre.x + r + 4.0f)).reduced (2, 4), juce::Justification::centredRight, true);

    // the microphone and its line to the cone
    const auto m = getMicPosition();
    g.setColour (kAccent.withAlpha (0.35f));
    g.drawLine (m.x, m.y, m.x, a.getBottom() - 4.0f, 1.0f);
    g.setColour (kAccent);
    g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, 18.0f).withCentre (m), 5.0f);
    g.setColour (background);
    g.drawRoundedRectangle (juce::Rectangle<float> (12.0f, 18.0f).withCentre (m), 5.0f, 1.2f);
    g.setColour (background.withAlpha (0.55f));
    for (int i = -1; i <= 1; ++i)
        g.drawHorizontalLine ((int) (m.y + 4.0f * (float) i), m.x - 4.0f, m.x + 4.0f);
}

void MicView::applyFromMouse (const juce::MouseEvent& e)
{
    const auto a = getPadArea();
    const float r = a.getHeight() * 0.5f;
    const float x0 = a.getX() + r + 6.0f;
    const float nx = juce::jlimit (0.0f, 1.0f, (e.position.x - x0) / r);
    const float ny = juce::jlimit (0.0f, 1.0f, (a.getBottom() - 8.0f - e.position.y) / (a.getHeight() - 22.0f));
    posAttachment->setValueAsPartOfGesture (posParam->convertFrom0to1 (nx));
    distAttachment->setValueAsPartOfGesture (distParam->convertFrom0to1 (ny));
}

void MicView::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    posAttachment->beginGesture();
    distAttachment->beginGesture();
    applyFromMouse (e);
}

void MicView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        applyFromMouse (e);
}

void MicView::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;
    dragging = false;
    posAttachment->endGesture();
    distAttachment->endGesture();
}

void MicView::mouseDoubleClick (const juce::MouseEvent&)
{
    posAttachment->setValueAsCompleteGesture (posParam->convertFrom0to1 (posParam->getDefaultValue()));
    distAttachment->setValueAsCompleteGesture (distParam->convertFrom0to1 (distParam->getDefaultValue()));
}

// ------------------------------------------------------------------------------------------ TunerView
juce::String TunerView::noteName (double hz, double& cents)
{
    static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const double midi = 69.0 + 12.0 * std::log2 (std::max (1.0e-3, hz) / 440.0);
    const int n = (int) std::lround (midi);
    cents = (midi - (double) n) * 100.0;
    const int idx = ((n % 12) + 12) % 12;
    return juce::String (names[idx]) + juce::String (n / 12 - 1);
}

void TunerView::update()
{
    const auto r = proc.getTunerReading();
    if (std::abs (r.hz - shownHz) > 0.01f || r.voiced != shownVoiced)
    {
        shownHz = r.hz;
        shownVoiced = r.voiced;
        repaint();
    }
}

void TunerView::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    g.setColour (background.withAlpha (0.97f));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (kAccent);
    g.fillRoundedRectangle (10.0f, 9.0f, 3.0f, 10.0f, 1.5f);
    g.setColour (textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText (tr ("p.tuner").toUpperCase(), 18, 6, 200, 16, juce::Justification::centredLeft, false);
    g.setFont (juce::Font (11.0f));
    g.drawText (tr ("tuner.muted"), getLocalBounds().withTrimmedRight (12).withHeight (26), juce::Justification::centredRight, true);

    const bool have = shownVoiced && shownHz > 20.0f;
    double cents = 0.0;
    const juce::String note = have ? noteName (shownHz, cents) : juce::String ("--");
    const bool inTune = have && std::abs (cents) < 4.0;

    g.setColour (inTune ? sage : text);
    g.setFont (juce::Font (84.0f, juce::Font::bold));
    g.drawText (note, juce::Rectangle<int> (getWidth() / 2 - 150, 40, 300, 100), juce::Justification::centred, false);
    g.setColour (textDim);
    g.setFont (juce::Font (16.0f));
    juce::String info = have ? juce::String (shownHz, 1) + " Hz   " + (cents >= 0 ? "+" : "") + juce::String (cents, 0) + " ct"
                             : tr ("tuner.noSignal");
    if (inTune)
        info = tr ("tuner.inTune") + "   " + juce::String (shownHz, 1) + " Hz";
    g.drawText (info, juce::Rectangle<int> (getWidth() / 2 - 200, 140, 400, 24), juce::Justification::centred, false);

    // scale -50..+50 cents
    const auto bar = juce::Rectangle<float> ((float) getWidth() * 0.5f - 300.0f, 192.0f, 600.0f, 8.0f);
    g.setColour (panel);
    g.fillRoundedRectangle (bar, 4.0f);
    g.setColour (sage.withAlpha (0.45f));
    g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, bar.getHeight()).withCentre (bar.getCentre()), 3.0f);
    g.setFont (juce::Font (10.0f));
    for (int c = -50; c <= 50; c += 10)
    {
        const float x = bar.getCentreX() + (float) c * bar.getWidth() / 100.0f;
        g.setColour (c == 0 ? text : textDim);
        g.drawLine (x, bar.getBottom() + 2.0f, x, bar.getBottom() + (c % 50 == 0 ? 12.0f : 7.0f), 1.0f);
        if (c % 50 == 0)
            g.drawText (juce::String (c), juce::Rectangle<float> (40.0f, 12.0f).withCentre ({ x, bar.getBottom() + 20.0f }).toNearestInt(),
                        juce::Justification::centred, false);
    }
    if (have)
    {
        const float cc = (float) juce::jlimit (-50.0, 50.0, cents);
        const float x = bar.getCentreX() + cc * bar.getWidth() / 100.0f;
        g.setColour (inTune ? sage : kAccent);
        juce::Path p;
        p.addTriangle (x - 9.0f, bar.getY() - 14.0f, x + 9.0f, bar.getY() - 14.0f, x, bar.getY() - 1.0f);
        g.fillPath (p);
        g.drawText (cents < 0 ? tr ("tuner.flat") : tr ("tuner.sharp"), juce::Rectangle<float> (80.0f, 14.0f).withCentre ({ x, bar.getY() - 24.0f }).toNearestInt(),
                    juce::Justification::centred, false);
    }
}

// ------------------------------------------------------------------------------------------ status text under the file chooser
class AmpEditor::CabinetNote : public juce::Component, private gui::LanguageAware
{
public:
    explicit CabinetNote (AmpProcessor& p) : proc (p) {}
    void update()
    {
        const bool file = proc.getState().getRawParameterValue (ids::cabinet)->load() > (float) kCabFile - 0.5f;
        const int st = file ? proc.getIrStatus() : -1;
        if (st != shown)
        {
            shown = st;
            repaint();
        }
    }
    void paint (juce::Graphics& g) override
    {
        if (shown < 0)
            return;
        using namespace gui::theme;
        const char* key = shown == kIrReady ? "cab.ready" : shown == kIrLoading ? "cab.loading" : shown == kIrMissing ? "cab.missing" : "cab.noFile";
        g.setColour (shown == kIrReady ? sage : kAccent);
        g.setFont (juce::Font (10.0f));
        g.drawFittedText (tr (key), getLocalBounds(), juce::Justification::topLeft, 2, 0.9f);
    }

private:
    void languageChanged() override { repaint(); }
    AmpProcessor& proc;
    int shown = -1;
};

// ------------------------------------------------------------------------------------------ editor
AmpEditor::AmpEditor (AmpProcessor& p)
    : OfxEditorBase (p, 900, 520),
      proc (p),
      header (p.getState(), p.getPresets(), "Amp", kAccent),
      panelInput ("p.input", kAccent),
      panelGate ("p.gate", kAccent),
      panelComp ("p.comp", kAccent),
      panelWah ("p.wah", kAccent),
      panelPedal ("p.pedal", kAccent),
      panelHead ("p.head", kAccent),
      panelCab ("p.cabinet", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 1, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 1, "m.out"),
      inputKnob (p.getState(), ids::input, "k.input", kAccent),
      gateThresholdKnob (p.getState(), ids::gateThreshold, "k.threshold", kAccent),
      compAmountKnob (p.getState(), ids::compAmount, "k.amount", kAccent),
      wahPositionKnob (p.getState(), ids::wahPosition, "k.position", kAccent),
      wahSensKnob (p.getState(), ids::wahSens, "k.sens", kAccent),
      pedalDriveKnob (p.getState(), ids::pedalDrive, "k.drive", kAccent),
      pedalToneKnob (p.getState(), ids::pedalTone, "k.tone", kAccent),
      pedalLevelKnob (p.getState(), ids::pedalLevel, "k.level", kAccent),
      gainKnob (p.getState(), ids::gain, "k.gain", kAccent),
      bassKnob (p.getState(), ids::bass, "k.bass", kAccent),
      midKnob (p.getState(), ids::mid, "k.mid", kAccent),
      trebleKnob (p.getState(), ids::treble, "k.treble", kAccent),
      presenceKnob (p.getState(), ids::presence, "k.presence", kAccent),
      masterKnob (p.getState(), ids::master, "k.master", kAccent),
      sagKnob (p.getState(), ids::sag, "k.sag", kAccent),
      micPositionKnob (p.getState(), ids::micPosition, "k.micPos", kAccent),
      micDistanceKnob (p.getState(), ids::micDistance, "k.micDist", kAccent),
      outputKnob (p.getState(), ids::output, "k.output", kAccent),
      gateToggle (p.getState(), ids::gateOn, "t.on", kAccent),
      compToggle (p.getState(), ids::compOn, "t.on", kAccent),
      brightToggle (p.getState(), ids::bright, "t.bright", kAccent),
      tunerToggle (p.getState(), ids::tunerOn, "t.tuner", kAccent),
      wahModeChoice (p.getState(), ids::wahMode, "k.wahMode"),
      pedalChoice (p.getState(), ids::pedal, "k.pedal"),
      cabinetChoice (p.getState(), ids::cabinet, "k.cabinet"),
      qualityChoice (p.getState(), ids::quality, "k.quality"),
      channelSelect (p.getState(), ids::channel, kAccent),
      irPicker (kAccent),
      micView (p.getState()),
      tunerView (p)
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 900, 40);

    // meters on both sides
    place (meterIn, 6, 46, 30, 466);
    place (meterOut, 864, 46, 30, 466);

    // row 1: pedal strip
    const int y1 = 46, h1 = 124, ky = 72, kh = 96;
    place (panelInput, 42, y1, 70, h1);
    place (panelGate, 118, y1, 124, h1);
    place (panelComp, 248, y1, 124, h1);
    place (panelWah, 378, y1, 200, h1);
    place (panelPedal, 584, y1, 272, h1);
    place (inputKnob, 45, ky, 64, kh);
    place (gateToggle, 122, ky + 36, 58, 22);
    place (gateThresholdKnob, 182, ky, 56, kh);
    place (compToggle, 252, ky + 36, 58, 22);
    place (compAmountKnob, 312, ky, 56, kh);
    place (wahModeChoice, 382, ky + 10, 74, 44);
    place (wahPositionKnob, 460, ky, 56, kh);
    place (wahSensKnob, 518, ky, 56, kh);
    place (pedalChoice, 588, ky + 10, 82, 44);
    place (pedalDriveKnob, 674, ky, 58, kh);
    place (pedalToneKnob, 734, ky, 58, kh);
    place (pedalLevelKnob, 794, ky, 58, kh);

    // row 2: head
    place (panelHead, 42, 176, 816, 176);
    place (channelSelect, 52, 204, 330, 26);
    place (brightToggle, 394, 206, 84, 22);
    for (int i = 0; i < 7; ++i)
    {
        gui::OfxKnob* k[7] = { &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &masterKnob, &sagKnob };
        place (*k[i], 50 + i * 115, 236, 108, 112);
    }

    // row 3: cabinet
    place (panelCab, 42, 358, 816, 154);
    place (cabinetChoice, 52, 386, 190, 44);
    place (irPicker, 52, 436, 190, 26);
    cabNote = std::make_unique<CabinetNote> (p);
    place (*cabNote, 52, 466, 190, 30);
    place (micView, 256, 384, 210, 120);
    place (micPositionKnob, 478, 388, 66, 100);
    place (micDistanceKnob, 550, 388, 66, 100);
    place (qualityChoice, 646, 388, 90, 44);
    place (tunerToggle, 646, 444, 100, 24);
    place (outputKnob, 770, 388, 72, 100);

    // tuner overlay over rows 1 and 2
    place (tunerView, 42, 46, 816, 306);
    tunerView.setVisible (false);

    irPicker.setFile (p.getImpulseResponseFile());
    irPicker.onFileChosen = [this] (const juce::File& f) { proc.loadImpulseResponse (f); };

    finishSetup();
    startTimerHz (30);
}

AmpEditor::~AmpEditor()
{
    stopTimer();
}

void AmpEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterIn)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOut)));

    const bool tuner = proc.getState().getRawParameterValue (ids::tunerOn)->load() > 0.5f;
    if (tuner != tunerView.isVisible())
        tunerView.setVisible (tuner);
    if (tuner)
        tunerView.update();

    if (irPicker.getFile() != proc.getImpulseResponseFile())
        irPicker.setFile (proc.getImpulseResponseFile());
    cabNote->update();
}
} // namespace ofx::amp
