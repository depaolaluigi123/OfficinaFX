#include "AudioToMidiEditor.h"

#include "ChordName.h"

namespace ofx::a2m
{
namespace th = gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff57b8c9 }; // teal
    constexpr double kRollSeconds = 8.0;
    constexpr float kKeys = 46.0f;

    bool isBlack (int note) noexcept
    {
        const int pc = note % 12;
        return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    }

    juce::Colour velocityColour (int velocity)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (float) velocity / 127.0f);
        // soft: blue, middle: green, hard: orange
        return t < 0.5f ? juce::Colour (0xff5b7fd1).interpolatedWith (juce::Colour (0xff7fc383), t * 2.0f)
                        : juce::Colour (0xff7fc383).interpolatedWith (juce::Colour (0xffe8924a), (t - 0.5f) * 2.0f);
    }

    juce::String pitchName (int pc) { return ofx::tr ("a2m.note." + juce::String (pc)); }

    float value (AudioToMidiProcessor& p, const char* id) { return p.getState().getRawParameterValue (id)->load(); }
} // namespace

std::vector<int> PianoRoll::soundingNotes() const
{
    std::vector<int> notes;
    for (int n = 0; n < 128; ++n)
        if (proc.isSounding (n))
            notes.push_back (n);
    return notes;
}

juce::String PianoRoll::currentName() const
{
    return chordName (soundingNotes(), pitchName);
}

void PianoRoll::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 6.0f);

    const bool bass = juce::roundToInt (value (proc, ids::instrument)) == kBass;
    const int shift = 12 * juce::roundToInt (value (proc, ids::octave)) + juce::roundToInt (value (proc, ids::semitone));
    const int lowest = juce::jlimit (0, 100, (bass ? 26 : 38) + shift);
    const int highest = juce::jlimit (lowest + 12, 127, (bass ? 67 : 88) + shift);
    const int rows = highest - lowest + 1;
    const auto area = b.reduced (4.0f);
    const float rowH = area.getHeight() / (float) rows;
    auto yOf = [&] (int note) { return area.getBottom() - (float) (juce::jlimit (lowest, highest, note) - lowest + 1) * rowH; };

    const float x0 = area.getX() + kKeys, x1 = area.getRight();
    for (int n = lowest; n <= highest; ++n)
    {
        const float y = yOf (n);
        if (isBlack (n))
        {
            g.setColour (juce::Colour (0xff171a1f));
            g.fillRect (x0, y, x1 - x0, rowH);
        }
        if (n % 12 == 0)
        {
            g.setColour (th::border);
            g.fillRect (x0, y + rowH - 1.0f, x1 - x0, 1.0f);
        }
        // keyboard
        g.setColour (proc.isSounding (n) ? kAccent : isBlack (n) ? juce::Colour (0xff2b2f36) : juce::Colour (0xffc9cdd3));
        g.fillRect (area.getX(), y + 0.3f, isBlack (n) ? kKeys * 0.66f : kKeys - 3.0f, juce::jmax (1.0f, rowH - 0.6f));
        if (n % 12 == 0)
        {
            g.setColour (th::background);
            g.setFont (juce::Font (9.0f, juce::Font::bold));
            g.drawText (pitchName (0) + juce::String (n / 12 - 1),
                        juce::Rectangle<float> (area.getX() + 2.0f, y - 2.0f, kKeys - 8.0f, rowH + 4.0f).toNearestInt(),
                        juce::Justification::centredRight, false);
        }
    }

    // time grid: one line per second
    const double rate = proc.getRate();
    const auto now = proc.getTime() - proc.getLatencySamples();
    const auto from = now - (std::int64_t) (kRollSeconds * rate);
    auto xOf = [&] (std::int64_t t) { return x0 + (float) ((double) (t - from) / (kRollSeconds * rate)) * (x1 - x0); };
    g.setColour (th::border.withAlpha (0.6f));
    for (std::int64_t t = (from / (std::int64_t) rate + 1) * (std::int64_t) rate; t < now; t += (std::int64_t) rate)
        if (t > 0)
            g.fillRect (xOf (t), area.getY(), 1.0f, area.getHeight());

    // notes: the events of the window, plus some before it for notes that started earlier
    std::int64_t onTime[128];
    int onVelocity[128] = {};
    std::fill (std::begin (onTime), std::end (onTime), (std::int64_t) -1);
    auto bar = [&] (int note, std::int64_t start, std::int64_t end, int velocity)
    {
        if (end < from)
            return;
        const float left = juce::jmax (x0, xOf (start)), right = juce::jmin (x1, xOf (end));
        if (right <= left)
            return;
        const auto r = juce::Rectangle<float> (left, yOf (note) + 0.5f, juce::jmax (2.0f, right - left), juce::jmax (2.0f, rowH - 1.0f));
        g.setColour (velocityColour (velocity));
        g.fillRoundedRectangle (r, 2.0f);
    };
    for (const auto& e : proc.getTake().read (from - (std::int64_t) (30.0 * rate)))
    {
        const int kind = e.status & 0xf0;
        if (kind != 0x90 && kind != 0x80)
            continue;
        if (onTime[e.data1] >= 0)
        {
            bar (e.data1, onTime[e.data1], e.time, onVelocity[e.data1]);
            onTime[e.data1] = -1;
        }
        if (kind == 0x90)
        {
            onTime[e.data1] = e.time;
            onVelocity[e.data1] = e.data2;
        }
    }
    for (int n = 0; n < 128; ++n)
        if (onTime[n] >= 0)
            bar (n, onTime[n], juce::jmax (now, onTime[n]), onVelocity[n]);

    // what sounds now
    const auto name = currentName();
    auto box = juce::Rectangle<float> (x0 + 8.0f, area.getY() + 6.0f, 260.0f, 38.0f);
    g.setColour (name.isEmpty() ? th::textDim.withAlpha (0.5f) : th::text);
    g.setFont (juce::Font (name.isEmpty() ? 13.0f : 30.0f, juce::Font::bold));
    g.drawText (name.isEmpty() ? ofx::tr ("a2m.play") : name, box.toNearestInt(), juce::Justification::centredLeft, true);

    g.setColour (th::border);
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
}

void GateMeter::update()
{
    const float now = juce::jmax (-100.0f, proc.getMeters().take (kMeterIn));
    level = now > level ? now : juce::jmax (now, level - 2.5f);
    repaint();
}

void GateMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const auto text = b.removeFromBottom (16.0f);
    g.setColour (th::textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (ofx::tr ("a2m.in"), text.toNearestInt(), juce::Justification::centred, false);
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 3.0f);
    auto yOf = [&] (float db) { return b.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 80.0f) / 80.0f) * b.getHeight(); };
    const float gateDb = value (proc, ids::gate);
    g.setColour (level > -6.0f ? th::meterHigh : level > gateDb ? th::meterLow : th::textDim.withAlpha (0.5f));
    g.fillRect (b.getX() + 3.0f, yOf (level), b.getWidth() - 6.0f, b.getBottom() - yOf (level));
    g.setColour (kAccent);
    g.fillRect (b.getX(), yOf (gateDb) - 1.0f, b.getWidth(), 2.0f);
    g.setFont (juce::Font (8.0f, juce::Font::bold));
    g.drawText (ofx::tr ("a2m.gateLabel"), juce::Rectangle<float> (b.getX(), yOf (gateDb) - 12.0f, b.getWidth(), 10.0f).toNearestInt(),
                juce::Justification::centred, false);
}

void TakeButton::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (th::panelRaised.brighter (isMouseOver() ? 0.15f : 0.0f));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (onDrag != nullptr ? kAccent : th::border);
    g.drawRoundedRectangle (b, 5.0f, 1.0f);
    g.setColour (th::text);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText (ofx::tr (key), getLocalBounds(), juce::Justification::centred, true);
}

void TakeButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragged && onDrag != nullptr && e.getDistanceFromDragStart() > 6)
    {
        dragged = true;
        onDrag();
    }
}

void TakeButton::mouseUp (const juce::MouseEvent& e)
{
    if (! dragged && onClick != nullptr && getLocalBounds().contains (e.getPosition()))
        onClick();
}

void AudioToMidiEditor::Captions::paint (juce::Graphics& g)
{
    g.setColour (th::textDim);
    g.setFont (juce::Font (11.0f));
    g.drawText (ofx::tr ("a2m.heard").replace ("{0}", juce::String (proc.getHeardTuning(), 1)), 858, 464, 114, 14,
                juce::Justification::centred, true);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText (ofx::tr ("a2m.response"), 256, 388, 292, 14, juce::Justification::centred, false);
    g.drawText (ofx::tr ("a2m.audio"), 16, 574, 216, 14, juce::Justification::centred, false);
    const bool perVoice = juce::roundToInt (value (proc, ids::channel)) == kChannelPerVoice;
    if (value (proc, ids::bend) > 0.5f && ! perVoice && juce::roundToInt (value (proc, ids::mode)) == kPoly)
    {
        g.setColour (th::meterMid);
        g.setFont (juce::Font (10.5f));
        g.drawFittedText (ofx::tr ("a2m.perVoiceNote"), 712, 483, 164, 28, juce::Justification::centred, 2);
    }
}

AudioToMidiEditor::AudioToMidiEditor (AudioToMidiProcessor& p)
    : OfxEditorBase (p, kWidth, kHeight),
      proc (p),
      header (p.getState(), p.getPresets(), "Audio to MIDI", kAccent),
      roll (p),
      meter (p),
      source ("a2m.p.source", kAccent),
      detection ("a2m.p.detection", kAccent),
      velocity ("a2m.p.velocity", kAccent),
      output ("a2m.p.output", kAccent),
      last ("a2m.p.take", kAccent),
      mode (p.getState(), ids::mode, kAccent),
      instrument (p.getState(), ids::instrument, kAccent),
      response (p.getState(), ids::response, kAccent),
      velocityMode (p.getState(), ids::velocityMode, kAccent),
      audio (p.getState(), ids::audio, kAccent),
      rangeLow (p.getState(), ids::rangeLow, "a2m.rangeLow", kAccent),
      rangeHigh (p.getState(), ids::rangeHigh, "a2m.rangeHigh", kAccent),
      sensitivity (p.getState(), ids::sensitivity, "a2m.sensitivity", kAccent),
      gate (p.getState(), ids::gate, "a2m.gate", kAccent),
      minLength (p.getState(), ids::minLength, "a2m.minLength", kAccent),
      retrigger (p.getState(), ids::retrigger, "a2m.retrigger", kAccent),
      maxNotes (p.getState(), ids::maxNotes, "a2m.maxNotes", kAccent),
      release (p.getState(), ids::release, "a2m.release", kAccent),
      fixedVelocity (p.getState(), ids::fixedVelocity, "a2m.fixedVelocity", kAccent),
      curve (p.getState(), ids::velocityCurve, "a2m.velocityCurve", kAccent),
      dynamics (p.getState(), ids::dynamics, "a2m.dynamics", kAccent),
      octave (p.getState(), ids::octave, "a2m.octave", kAccent),
      semitone (p.getState(), ids::semitone, "a2m.semitone", kAccent),
      bendRange (p.getState(), ids::bendRange, "a2m.bendRange", kAccent),
      tuning (p.getState(), ids::tuning, "a2m.tuning", kAccent),
      strength (p.getState(), ids::strength, "a2m.strength", kAccent),
      channel (p.getState(), ids::channel, "a2m.channel"),
      midiTiming (p.getState(), ids::midiTiming, "a2m.midiTiming"),
      quantise (p.getState(), ids::quantise, "a2m.quantise"),
      bend (p.getState(), ids::bend, "a2m.bend", kAccent),
      clear ("a2m.clear"),
      drag ("a2m.drag"),
      save ("a2m.save"),
      captions (p)
{
    place (header, 0, 0, kWidth, 40);
    place (roll, 8, 48, 928, 310);
    place (meter, 942, 48, 30, 310);

    place (source, 8, 366, 232, 260);
    place (mode, 20, 394, 208, 30);
    place (instrument, 20, 432, 208, 30);
    place (rangeLow, 38, 478, 78, 86);
    place (rangeHigh, 132, 478, 78, 86);
    place (audio, 20, 592, 208, 26);

    place (detection, 248, 366, 308, 260);
    place (response, 262, 404, 280, 28);
    place (sensitivity, 264, 446, 84, 84);
    place (gate, 360, 446, 84, 84);
    place (minLength, 456, 446, 84, 84);
    place (retrigger, 264, 536, 84, 84);
    place (maxNotes, 360, 536, 84, 84);
    place (release, 456, 536, 84, 84);

    place (velocity, 564, 366, 132, 260);
    place (velocityMode, 572, 394, 116, 28);
    place (fixedVelocity, 591, 428, 78, 64);
    place (curve, 591, 494, 78, 64);
    place (dynamics, 591, 560, 78, 64);

    place (output, 704, 366, 268, 260);
    place (channel, 718, 392, 140, 44);
    place (midiTiming, 718, 438, 140, 44);
    place (bend, 718, 510, 116, 28);
    place (bendRange, 878, 488, 80, 80);
    place (octave, 718, 538, 76, 80);
    place (semitone, 800, 538, 76, 80);

    place (last, 8, 632, 964, 62);
    place (quantise, 214, 644, 130, 44);
    place (strength, 358, 634, 80, 60);
    place (clear, 470, 650, 110, 30);
    place (drag, 600, 650, 150, 30);
    place (save, 770, 650, 150, 30);
    place (tuning, 878, 386, 80, 76);
    place (captions, 0, 0, kWidth, kHeight);
    tuning.setDoubleClickValue (440.0);

    clear.onClick = [this] { proc.clearTake(); };
    drag.onDrag = [this] { dragFile(); };
    save.onClick = [this] { saveFile(); };

    finishSetup();
    startTimerHz (30);
}

AudioToMidiEditor::~AudioToMidiEditor()
{
    stopTimer();
}

void AudioToMidiEditor::place (juce::Component& c, int x, int y, int w, int h)
{
    content.addAndMakeVisible (c);
    c.setBounds (x, y, w, h);
}

void AudioToMidiEditor::timerCallback()
{
    meter.update();
    roll.repaint();
    captions.repaint();
}

void AudioToMidiEditor::dragFile()
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("OfficinaFX")
                          .getChildFile ("Take " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ".mid");
    if (proc.writeMidiFile (file))
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

void AudioToMidiEditor::saveFile()
{
    chooser = std::make_unique<juce::FileChooser> (ofx::tr ("a2m.saveTitle"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                       .getChildFile ("Take.mid"),
                                                   "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [self = juce::Component::SafePointer<AudioToMidiEditor> (this)] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (self == nullptr || file == juce::File())
                                  return;
                              if (! self->proc.writeMidiFile (file.withFileExtension ("mid")))
                                  juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                                                    .withTitle (ofx::tr ("a2m.saveTitle"))
                                                                    .withMessage (ofx::tr ("a2m.saveFailed"))
                                                                    .withButton ("OK")
                                                                    .withAssociatedComponent (self.getComponent()),
                                                                nullptr);
                          });
}
} // namespace ofx::a2m
