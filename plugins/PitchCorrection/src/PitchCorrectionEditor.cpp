#include "PitchCorrectionEditor.h"

#include "PitchCorrectionIds.h"

#include <cmath>

namespace ofx::pitchcorrection
{
namespace
{
    const juce::Colour kAccent { 0xff7c9be0 };
    const bool kBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };

    NoteSet currentNotes (PitchCorrectionProcessor& p)
    {
        auto& st = p.getState();
        bool custom[12];
        for (int i = 0; i < 12; ++i)
            custom[i] = st.getRawParameterValue (ids::custom[i])->load() > 0.5f;
        return makeNoteSet ((int) std::lround ((double) st.getRawParameterValue (ids::key)->load()),
                            (int) std::lround ((double) st.getRawParameterValue (ids::scale)->load()), custom);
    }
} // namespace

juce::String noteName (int midi, bool withOctave)
{
    static const char* const keys[12] = { "note.C", "note.C", "note.D", "note.D", "note.E", "note.F",
                                          "note.F", "note.G", "note.G", "note.A", "note.A", "note.B" };
    const int pc = ((midi % 12) + 12) % 12;
    juce::String s = ofx::tr (keys[pc]);
    if (kBlack[pc])
        s << "#";
    if (withOctave)
        s << (int) std::floor ((double) midi / 12.0) - 1;
    return s;
}

// ------------------------------------------------------------------------------------------ graph
PitchGraph::PitchGraph (PitchCorrectionProcessor& p, juce::Colour a) : proc (p), accent (a)
{
    det.fill (-1.0f);
    cor.fill (-1.0f);
}

void PitchGraph::push (const PitchCorrectionProcessor::Reading& r)
{
    head = (head + 1) % kPoints;
    det[(size_t) head] = r.detected;
    cor[(size_t) head] = r.corrected;
    if (r.detected > 0.0f)
        centre += 0.05f * (r.detected - centre);
    repaint();
}

void PitchGraph::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);

    const float span = 16.0f; // semitones in view
    const float x0 = b.getX() + 34.0f, x1 = b.getRight() - 6.0f, top = b.getY() + 6.0f, bot = b.getBottom() - 6.0f;
    const float mid = std::round (centre);
    auto yOf = [&] (float m) { return bot - (m - (mid - span * 0.5f)) / span * (bot - top); };
    const NoteSet notes = currentNotes (proc);

    g.setFont (juce::Font (10.0f));
    for (int m = (int) mid - (int) span / 2 - 1; m <= (int) mid + (int) span / 2 + 1; ++m)
    {
        const float y = yOf ((float) m);
        if (y < top - 1.0f || y > bot + 1.0f)
            continue;
        const int pc = ((m % 12) + 12) % 12;
        const bool on = notes.allowed[pc];
        if (on)
        {
            g.setColour (accent.withAlpha (0.13f));
            g.fillRect (x0, juce::jmax (top, y - 0.5f * (bot - top) / span), x1 - x0,
                        juce::jmin (bot, y + 0.5f * (bot - top) / span) - juce::jmax (top, y - 0.5f * (bot - top) / span));
        }
        g.setColour (on ? accent.withAlpha (0.55f) : border);
        g.drawHorizontalLine ((int) y, x0, x1);
        if (on)
        {
            g.setColour (on ? text : textDim);
            g.drawText (noteName (m, pc == 0), juce::Rectangle<float> (b.getX() + 2.0f, y - 6.0f, 32.0f, 12.0f).toNearestInt(),
                        juce::Justification::centredRight, false);
        }
    }

    auto trace = [&] (const std::array<float, kPoints>& v, juce::Colour c, float thick)
    {
        juce::Path path;
        bool pen = false;
        for (int i = 0; i < kPoints; ++i)
        {
            const float val = v[(size_t) ((head + 1 + i) % kPoints)];
            if (val <= 0.0f)
            {
                pen = false;
                continue;
            }
            const float x = x0 + (x1 - x0) * (float) i / (float) (kPoints - 1);
            const float y = yOf (val); // what is out of view is clipped
            if (! pen)
                path.startNewSubPath (x, y), pen = true;
            else
                path.lineTo (x, y);
        }
        g.setColour (c);
        g.strokePath (path, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (x0, top, x1, bot).getSmallestIntegerContainer());
    trace (det, textDim, 1.0f);
    trace (cor, accent, 2.8f);
}

// ------------------------------------------------------------------------------------------ readout
void NoteReadout::set (const PitchCorrectionProcessor::Reading& r, double referenceHz)
{
    (void) referenceHz;
    const bool same = r.target == reading.target && std::abs (r.detected - reading.detected) < 0.02f;
    reading = r;
    cents = r.target >= 0 && r.detected > 0.0f ? 100.0 * ((double) r.detected - r.target) : 0.0;
    if (! same)
        repaint();
}

void NoteReadout::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
    const bool on = reading.target >= 0;
    g.setColour (on ? accent : textDim.withAlpha (0.5f));
    g.setFont (juce::Font (46.0f, juce::Font::bold));
    g.drawText (on ? noteName (reading.target, true) : ofx::tr ("tune.none"), getLocalBounds().removeFromTop (88),
                juce::Justification::centred, false);
    g.setFont (juce::Font (13.0f));
    g.setColour (textDim);
    if (on)
    {
        g.drawText (ofx::tr ("tune.detected") + ": " + (cents >= 0.0 ? "+" : "") + juce::String (juce::roundToInt (cents)) + " ct",
                    getLocalBounds().withTrimmedTop (92).removeFromTop (20), juce::Justification::centred, true);
    }
}

// ------------------------------------------------------------------------------------------ keyboard
NoteKeyboard::NoteKeyboard (PitchCorrectionProcessor& p, juce::Colour a) : proc (p), accent (a)
{
    refresh();
}

void NoteKeyboard::refresh()
{
    const auto n = currentNotes (proc);
    bool same = true;
    for (int i = 0; i < 12; ++i)
        same = same && n.allowed[i] == notes.allowed[i];
    notes = n;
    if (! same)
        repaint();
}

juce::Rectangle<float> NoteKeyboard::keyBounds (int pc) const
{
    static const int whiteIndex[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    const auto b = getLocalBounds().toFloat();
    const float ww = b.getWidth() / 7.0f;
    if (! kBlack[pc])
        return { b.getX() + ww * (float) whiteIndex[pc], b.getY(), ww, b.getHeight() };
    return { b.getX() + ww * (float) (whiteIndex[pc] + 1) - ww * 0.3f, b.getY(), ww * 0.6f, b.getHeight() * 0.6f };
}

int NoteKeyboard::keyAt (juce::Point<float> pos) const
{
    for (int pc = 0; pc < 12; ++pc)
        if (kBlack[pc] && keyBounds (pc).contains (pos))
            return pc;
    for (int pc = 0; pc < 12; ++pc)
        if (! kBlack[pc] && keyBounds (pc).contains (pos))
            return pc;
    return -1;
}

void NoteKeyboard::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    for (int pass = 0; pass < 2; ++pass)
        for (int pc = 0; pc < 12; ++pc)
        {
            if (kBlack[pc] != (pass == 1))
                continue;
            const auto r = keyBounds (pc).reduced (1.0f);
            const bool on = notes.allowed[pc];
            g.setColour (on ? (kBlack[pc] ? accent : accent.withAlpha (0.5f)) : (kBlack[pc] ? background : panelRaised));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (border.brighter (0.15f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            g.setColour (on ? juce::Colour (0xff10131a) : textDim);
            g.setFont (juce::Font (kBlack[pc] ? 9.0f : 11.0f, juce::Font::bold));
            g.drawText (noteName (pc, false), r.withTrimmedTop (r.getHeight() - 18.0f).toNearestInt(), juce::Justification::centred,
                        false);
        }
}

void NoteKeyboard::mouseUp (const juce::MouseEvent& e)
{
    const int pc = keyAt (e.position);
    if (pc < 0)
        return;
    auto& st = proc.getState();
    auto setBool = [&] (int i, bool v)
    {
        auto* prm = st.getParameter (ids::custom[i]);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (v ? 1.0f : 0.0f);
        prm->endChangeGesture();
    };
    auto* scale = st.getParameter (ids::scale);
    const bool isCustom = (int) std::lround ((double) st.getRawParameterValue (ids::scale)->load()) == kCustom;
    const NoteSet now = currentNotes (proc);
    if (! isCustom)
    {
        for (int i = 0; i < 12; ++i)
            setBool (i, now.allowed[i]);
        scale->beginChangeGesture();
        scale->setValueNotifyingHost (scale->convertTo0to1 ((float) kCustom));
        scale->endChangeGesture();
    }
    setBool (pc, ! now.allowed[pc]);
    refresh();
}

// ------------------------------------------------------------------------------------------ editor
PitchCorrectionEditor::PitchCorrectionEditor (PitchCorrectionProcessor& p)
    : OfxEditorBase (p, 820, 500),
      proc (p),
      header (p.getState(), p.getPresets(), "Pitch Correction", kAccent),
      panelPitch ("p.pitch", kAccent),
      panelScale ("p.scale", kAccent),
      panelCorr ("p.correction", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      graph (p, kAccent),
      readout (kAccent),
      keyboard (p, kAccent),
      keyChoice (p.getState(), ids::key, "c.key"),
      scaleChoice (p.getState(), ids::scale, "c.scale"),
      rangeChoice (p.getState(), ids::range, "c.range"),
      speedKnob (p.getState(), ids::speed, "k.speed", kAccent),
      amountKnob (p.getState(), ids::amount, "k.amount", kAccent),
      humanizeKnob (p.getState(), ids::humanize, "k.humanize", kAccent),
      vibratoKnob (p.getState(), ids::vibrato, "k.vibrato", kAccent),
      transposeKnob (p.getState(), ids::transpose, "k.transpose", kAccent),
      referenceKnob (p.getState(), ids::reference, "k.reference", kAccent),
      mixKnob (p.getState(), ids::mix, "k.mix", kAccent),
      outKnob (p.getState(), ids::outGain, "k.outGain", kAccent),
      formantToggle (p.getState(), ids::formant, "t.formant", kAccent),
      midiToggle (p.getState(), ids::midi, "t.midi", kAccent)
{
    referenceKnob.setDoubleClickValue (440.0);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 820, 40);
    place (meterIn, 8, 48, 34, 444);
    place (meterOut, 778, 48, 34, 444);

    place (panelPitch, 48, 48, 724, 208);
    place (graph, 58, 74, 540, 172);
    place (readout, 608, 74, 154, 172);

    place (panelScale, 48, 264, 724, 100);
    place (keyChoice, 58, 292, 68, 44);
    place (scaleChoice, 134, 292, 150, 44);
    place (keyboard, 300, 290, 460, 66);

    place (panelCorr, 48, 372, 724, 120);
    const int xs[8] = { 56, 132, 208, 284, 360, 436, 512, 588 };
    juce::Component* knobs[8] = { &speedKnob, &amountKnob, &humanizeKnob, &vibratoKnob, &transposeKnob, &referenceKnob, &mixKnob, &outKnob };
    for (int i = 0; i < 8; ++i)
        place (*knobs[i], xs[i], 396, 76, 92);
    place (rangeChoice, 672, 394, 94, 44);
    place (formantToggle, 672, 442, 94, 20);
    place (midiToggle, 672, 466, 94, 20);

    finishSetup();
    startTimerHz (30);
}

PitchCorrectionEditor::~PitchCorrectionEditor()
{
    stopTimer();
}

void PitchCorrectionEditor::update()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    const auto r = proc.getReading();
    graph.push (r);
    readout.set (r, 440.0);
    keyboard.refresh();
}
} // namespace ofx::pitchcorrection
