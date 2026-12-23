#include "StringResonatorEditor.h"

#include "StringResonatorIds.h"

namespace ofx::stringresonator
{
namespace
{
    const juce::Colour kAccent { 0xffd4b45a };
}

StringView::StringView (StringResonatorProcessor& p, juce::Colour a) : proc (p), accent (a)
{
    for (int k = 0; k < kVoices; ++k)
        phase[k] = 0.7f * (float) k;
}

void StringView::setLevels (const float* db)
{
    for (int k = 0; k < kVoices; ++k)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (db[k] + 54.0f) / 54.0f);
        const float target = proc.isVoiceActive (k) ? t * t : 0.0f;
        amp[k] += (target - amp[k]) * (target > amp[k] ? 0.6f : 0.2f);
        const float rate = 3.0f + 8.0f * juce::jlimit (0.0f, 1.0f, (float) (proc.getVoiceNote (k) - 24) / 72.0f);
        phase[k] += juce::MathConstants<float>::twoPi * rate / 30.0f;
        if (phase[k] > 1000.0f)
            phase[k] -= juce::MathConstants<float>::twoPi * 100.0f;
    }
    repaint();
}

void StringView::mouseDown (const juce::MouseEvent& e)
{
    const int k = juce::jlimit (0, kVoices - 1, (int) (e.position.x / ((float) getWidth() / (float) kVoices)));
    selected = k;
    if (onSelect)
        onSelect (k);
    repaint();
}

void StringView::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    const float colW = b.getWidth() / (float) kVoices;
    for (int k = 0; k < kVoices; ++k)
    {
        auto col = juce::Rectangle<float> (b.getX() + colW * (float) k, b.getY(), colW, b.getHeight());
        const bool active = proc.isVoiceActive (k);
        if (k == selected)
        {
            g.setColour (accent.withAlpha (0.10f));
            g.fillRoundedRectangle (col.reduced (3.0f), 4.0f);
            g.setColour (accent.withAlpha (0.7f));
            g.drawRoundedRectangle (col.reduced (3.0f), 4.0f, 1.2f);
        }
        g.setFont (juce::Font (13.0f, juce::Font::bold));
        g.setColour (active ? text : textDim.withAlpha (0.5f));
        g.drawText (StringResonatorProcessor::noteName (proc.getVoiceNote (k)), col.removeFromTop (24.0f).toNearestInt(),
                    juce::Justification::centred, false);
        const float cx = col.getCentreX(), top = col.getY() + 6.0f, bottom = col.getBottom() - 14.0f, h = bottom - top;
        g.setColour (border.brighter (0.3f));
        g.fillEllipse (cx - 4.0f, top - 4.0f, 8.0f, 8.0f);
        g.fillEllipse (cx - 4.0f, bottom - 4.0f, 8.0f, 8.0f);
        const float a = amp[k] * colW * 0.32f;
        auto build = [&] (juce::Path& p, float ph)
        {
            p.clear();
            for (int i = 0; i <= 40; ++i)
            {
                const float t = (float) i / 40.0f;
                const float dx = a * (std::sin (juce::MathConstants<float>::pi * t) * std::cos (ph)
                                      + 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * t) * std::cos (2.0f * ph + 1.0f));
                if (i == 0)
                    p.startNewSubPath (cx + dx, top + t * h);
                else
                    p.lineTo (cx + dx, top + t * h);
            }
        };
        if (a > 0.5f)
        {
            build (pathGhost, phase[k] - 0.7f);
            g.setColour (accent.withAlpha (0.25f));
            g.strokePath (pathGhost, juce::PathStrokeType (3.0f));
        }
        build (pathMain, phase[k]);
        g.setColour (active ? accent : textDim.withAlpha (0.4f));
        g.strokePath (pathMain, juce::PathStrokeType (active ? 1.8f : 1.0f));
    }
}

StringResonatorEditor::StringResonatorEditor (StringResonatorProcessor& p)
    : OfxEditorBase (p, 780, 430),
      proc (p),
      header (p.getState(), p.getPresets(), "String Resonator", kAccent),
      panelStrings ("p.strings", kAccent),
      panelString ("p.string", kAccent),
      panelTuning ("p.tuning", kAccent),
      panelSound ("p.sound", kAccent),
      panelMeters ("p.meters", kAccent),
      view (p, kAccent),
      rootKnob (p.getState(), ids::root, "k.root", kAccent),
      decayKnob (p.getState(), ids::decay, "k.decay", kAccent),
      brightKnob (p.getState(), ids::brightness, "k.brightness", kAccent),
      detuneKnob (p.getState(), ids::detune, "k.detune", kAccent),
      lowCutKnob (p.getState(), ids::lowCut, "k.lowCut", kAccent),
      mixKnob (p.getState(), ids::mix, "k.mix", kAccent),
      outKnob (p.getState(), ids::outGain, "k.outGain", kAccent),
      chordChoice (p.getState(), ids::chord, "c.chord"),
      modeChoice (p.getState(), ids::mode, "c.mode"),
      polarityChoice (p.getState(), ids::polarity, "c.polarity"),
      midiToggle (p.getState(), ids::midi, "t.midi", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 780, 40);
    place (panelStrings, 8, 48, 452, 262);
    place (panelString, 468, 48, 204, 116);
    place (panelTuning, 8, 318, 452, 106);
    place (panelSound, 468, 172, 204, 252);
    place (panelMeters, 680, 48, 92, 376);

    place (view, 16, 76, 436, 226);
    view.onSelect = [this] (int k) { select (k); };

    selLabel.setFont (juce::Font (12.0f, juce::Font::bold));
    selLabel.setColour (juce::Label::textColourId, kAccent);
    selLabel.setJustificationType (juce::Justification::centredRight);
    selLabel.setInterceptsMouseClicks (false, false);
    place (selLabel, 600, 52, 64, 16);

    auto& st = p.getState();
    for (int k = 1; k <= kVoices; ++k)
    {
        noteKnobs.push_back (std::make_unique<gui::OfxKnob> (st, ids::note (k), "k.note", kAccent));
        levelKnobs.push_back (std::make_unique<gui::OfxKnob> (st, ids::level (k), "k.level", kAccent));
        panKnobs.push_back (std::make_unique<gui::OfxKnob> (st, ids::pan (k), "k.pan", kAccent));
        panKnobs.back()->setDoubleClickValue (0.0);
        place (*noteKnobs.back(), 474, 74, 64, 84);
        place (*levelKnobs.back(), 540, 74, 64, 84);
        place (*panKnobs.back(), 606, 74, 64, 84);
    }

    place (chordChoice, 16, 346, 130, 44);
    place (rootKnob, 158, 330, 70, 90);
    place (midiToggle, 244, 366, 84, 24);
    place (modeChoice, 342, 346, 106, 44);

    place (polarityChoice, 474, 198, 192, 44);
    place (decayKnob, 474, 248, 64, 84);
    place (brightKnob, 540, 248, 64, 84);
    place (detuneKnob, 606, 248, 64, 84);
    place (lowCutKnob, 474, 334, 64, 84);
    place (mixKnob, 540, 334, 64, 84);
    place (outKnob, 606, 334, 64, 84);

    place (meterIn, 686, 76, 38, 340);
    place (meterOut, 728, 76, 38, 340);

    pChord = p.getState().getRawParameterValue (ids::chord);
    pMidi = p.getState().getRawParameterValue (ids::midi);
    select (0);
    finishSetup();
    startTimerHz (30);
}

StringResonatorEditor::~StringResonatorEditor()
{
    stopTimer();
}

void StringResonatorEditor::select (int k)
{
    for (int i = 0; i < kVoices; ++i)
    {
        noteKnobs[(size_t) i]->setVisible (i == k);
        levelKnobs[(size_t) i]->setVisible (i == k);
        panKnobs[(size_t) i]->setVisible (i == k);
    }
    selLabel.setText ("#" + juce::String (k + 1), juce::dontSendNotification);
    lastEnabled = -1;
}

void StringResonatorEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    float lv[kVoices];
    for (int k = 0; k < kVoices; ++k)
        lv[k] = m.take (kMeterVoice0 + k);
    view.setLevels (lv);

    const bool custom = (int) std::lround (pChord->load()) == kCustom, midi = pMidi->load() > 0.5f;
    const int state = (custom ? 1 : 0) | (midi ? 2 : 0);
    if (state != lastEnabled)
    {
        lastEnabled = state;
        const bool notesOn = custom && ! midi;
        for (auto& k : noteKnobs)
        {
            k->setEnabled (notesOn);
            k->setAlpha (notesOn ? 1.0f : 0.4f);
        }
        rootKnob.setEnabled (! custom && ! midi);
        rootKnob.setAlpha (custom || midi ? 0.4f : 1.0f);
    }
}
} // namespace ofx::stringresonator
