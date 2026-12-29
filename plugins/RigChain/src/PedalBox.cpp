// OfficinaFX Rig Chain - one place of the chain in the editor. GPLv3.
#include "PedalBox.h"

#include "DelayPedal.h"

#include <ofx/core/Translations.h>

namespace ofx::rigchain
{
using namespace gui::theme;

namespace
{
juce::Colour categoryColour (Category c)
{
    switch (c)
    {
        case Category::Utility: return juce::Colour (0xff3b414a);
        case Category::Dynamics: return juce::Colour (0xff2f4a5c);
        case Category::Drive: return juce::Colour (0xff5c3a2c);
        case Category::Filter: return juce::Colour (0xff45355c);
        case Category::Pitch: return juce::Colour (0xff592e49);
        case Category::Modulation: return juce::Colour (0xff2b5048);
        case Category::Time: return juce::Colour (0xff33405f);
        case Category::Nam: return juce::Colour (0xff57502c);
        default: return panel;
    }
}

const char* categoryKey (Category c)
{
    static constexpr const char* keys[] = { "", "rig.cat.Utility", "rig.cat.Dynamics", "rig.cat.Drive",
                                            "rig.cat.Filter", "rig.cat.Pitch", "rig.cat.Modulation", "rig.cat.Time", "rig.cat.Nam" };
    return keys[(int) c];
}

juce::String word (const juce::String& english)
{
    const auto key = "choice." + english;
    return core::Translations::get().contains (key) ? tr (key) : english;
}

void fitted (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, float size, juce::Colour c, bool bold = false)
{
    g.setColour (c);
    g.setFont (juce::Font (size, bold ? juce::Font::bold : juce::Font::plain));
    g.drawFittedText (s, r, juce::Justification::centred, 1, 0.75f);
}

const juce::String kDrag = "rigpedal:";

// the Guitar Synth: 5 x 3 knobs in this order, k16 on as text buttons at the sides of the footswitch
constexpr int kSynthOrder[15] = { 0, 2, 1, 6, 7, 3, 8, 4, 9, 10, 11, 12, 13, 14, 5 };
constexpr int kSynthChoice = 15;
/** The knob of a mode, transistor, tube or version choice, shown on a button left of the footswitch; -1 = none. */
int typeKnob (int type)
{
    if (type == Octaver)
        return 0;
    return type == TrebleBooster || type == TransistorFuzz || type == TubeDrive || type == SustainFuzz ? pedalInfo (type).numKnobs - 1 : -1;
}

/** The rotary: the speed selector under its two rows of knobs (Speed, knob 0, is no knob). */
const juce::Rectangle<int> kSpeedName { 66, 123, 100, 22 };

/** "1/8", "1/8.", "1/8T", "2b.": the delay's subdivision on its small button. */
juce::String shortDivision (int index)
{
    static constexpr const char* values[10] = { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1/1", "2b", "4b", "8b" };
    static constexpr const char* kinds[3] = { "", ".", "T" };
    return juce::String (values[index / 3]) + kinds[index % 3];
}
} // namespace

juce::PopupMenu::Options menuOptions (juce::Component& target)
{
    return juce::PopupMenu::Options()
        .withTargetComponent (&target)
        .withParentComponent (target.findParentComponentOfClass<juce::AudioProcessorEditor>());
}

// ---------------------------------------------------------------- compact file picker
CompactFile::CompactFile (juce::Colour accent, const char* emptyKey) : gui::FilePicker (accent), colour (accent), key (emptyKey) {}

void CompactFile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xff17191d));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (isMouseOver() ? colour : border);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    auto inner = getLocalBounds().reduced (4, 0);
    if (const auto cross = getClearArea(); ! cross.isEmpty())
    {
        const auto c = cross.toFloat().withSizeKeepingCentre (7.0f, 7.0f);
        g.setColour (textDim);
        g.drawLine (c.getX(), c.getY(), c.getRight(), c.getBottom(), 1.4f);
        g.drawLine (c.getX(), c.getBottom(), c.getRight(), c.getY(), 1.4f);
        inner.removeFromRight (cross.getWidth() - 4);
    }
    const auto shown = getDisplayText();
    const bool empty = getFile() == juce::File();
    const bool noFile = empty && shown == tr ("gui.noFile");
    const bool fine = empty || shown == getFile().getFileName();
    // a problem is shown by the colour and the full text by the tooltip; the name keeps the space
    g.setColour (noFile ? colour : fine ? text : juce::Colour (0xffe0705c));
    g.setFont (juce::Font (11.0f));
    g.drawText (noFile ? tr (key) : shown, inner, juce::Justification::centred, true);
}

// ---------------------------------------------------------------- knob
PedalKnob::PedalKnob (RigChainProcessor& p, int pos, int i) : proc (p), position (pos), index (i)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffe9d9b0));
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::SliderParameterAttachment> (*proc.getState().getParameter (ids::knob (position, index)), slider);
    slider.onValueChange = [this] { repaint(); };
    slider.onRightClick = [this] { openEntry(); };
}

void PedalKnob::Dial::mouseDown (const juce::MouseEvent& e)
{
    rightPress = e.mods.isRightButtonDown();
    if (! rightPress)
        Slider::mouseDown (e);
    else if (isEnabled())
        onRightClick();
}

void PedalKnob::Dial::mouseDrag (const juce::MouseEvent& e)
{
    if (! rightPress)
        Slider::mouseDrag (e);
}

void PedalKnob::Dial::mouseUp (const juce::MouseEvent& e)
{
    if (! rightPress)
        Slider::mouseUp (e);
}

void PedalKnob::Dial::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! rightPress)
        Slider::mouseDoubleClick (e);
}

void PedalKnob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isRightButtonDown() && slider.isEnabled())
        openEntry();
}

void PedalKnob::openEntry()
{
    entry.open (*this, getLocalBounds().removeFromBottom (11), getValueText(),
                slider.findColour (juce::Slider::rotarySliderFillColourId), [this] (const juce::String& t) { applyText (t); });
}

void PedalKnob::applyText (const juce::String& typed)
{
    juce::StringArray names;
    for (const auto& s : stepNames (def))
        names.add (word (s));
    float k01 = 0.0f;
    if (typed.trim() == getValueText() || ! parseKnob (def, typed, names, k01))
        return;
    juce::Slider::ScopedDragNotification gesture (slider);
    slider.setValue (k01, juce::sendNotificationSync);
}

void PedalKnob::setDefinition (const KnobDef& d)
{
    if (juce::String (def.label) != d.label)
        entry.close(); // the place holds another pedal
    def = d;
    // a double click brings back the default; a pan goes to the centre
    slider.setDoubleClickReturnValue (true, juce::String (d.label).startsWith ("Pan ") ? 0.5 : (double) d.def);
    repaint();
}

juce::String PedalKnob::getCaption() const { return tr ("rig.k." + juce::String (def.label)); }

juce::String PedalKnob::getValueText() const
{
    const float v = (float) slider.getValue();
    return def.law == Law::Steps ? word (knobText (def, v)) : knobText (def, v);
}

void PedalKnob::paint (juce::Graphics& g)
{
    fitted (g, getCaption(), getLocalBounds().removeFromTop (11), 9.5f, textDim.brighter (0.4f));
    fitted (g, getValueText(), getLocalBounds().removeFromBottom (11), 9.5f, text);
}

void PedalKnob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (11).withTrimmedBottom (11));
}

// ---------------------------------------------------------------- footswitch
void PedalBox::Footswitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (30.0f, 30.0f);
    g.setColour (juce::Colour (0xffb9bfc7).darker (down ? 0.3f : highlighted ? 0.0f : 0.12f));
    g.fillEllipse (r);
    g.setColour (juce::Colour (0xff5b626c));
    g.drawEllipse (r.reduced (1.0f), 2.0f);
    g.drawEllipse (r.reduced (7.0f), 1.5f);
}

void PedalBox::Arrow::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float alpha = isEnabled() ? 1.0f : 0.25f;
    g.setColour (juce::Colour (0xff17191d).withAlpha (alpha));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour ((isEnabled() && highlighted ? gui::theme::text : border.brighter (0.3f)).withAlpha (alpha));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    const float x = r.getCentreX() + (down ? 1.0f : 0.0f), y = r.getCentreY(), side = right ? 1.0f : -1.0f;
    juce::Path triangle;
    triangle.addTriangle (x - 4.0f * side, y - 6.0f, x - 4.0f * side, y + 6.0f, x + 5.0f * side, y);
    g.setColour (gui::theme::text.withAlpha (alpha));
    g.fillPath (triangle);
}

// ---------------------------------------------------------------- box
PedalBox::PedalBox (RigChainProcessor& p, int pos, std::function<void()> c)
    : proc (p), position (pos), changed (std::move (c)), file (juce::Colour (0xffd9b44a), "rig.loadModel")
{
    addChildComponent (footswitch);
    footAttachment = std::make_unique<juce::ButtonParameterAttachment> (*proc.getState().getParameter (ids::on (position)), footswitch);
    remove.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    remove.onClick = [this]
    {
        // the boxes are rebuilt by the change, so not from inside the click
        juce::Component::SafePointer<PedalBox> self (this);
        juce::MessageManager::callAsync ([self]
        {
            if (self != nullptr)
            {
                self->proc.removePedal (self->position);
                self->changed();
            }
        });
    };
    addChildComponent (remove);
    tapButton.onClick = [this] { tap (juce::Time::getMillisecondCounterHiRes()); };
    addChildComponent (tapButton);
    divisionButton.onClick = [this] { showDivisionMenu(); };
    addChildComponent (divisionButton);
    typeButton.onClick = [this] { showChoiceMenu (typeKnob (type)); };
    addChildComponent (typeButton);
    slowerArrow.onClick = [this] { stepSpeed (-1); };
    addChildComponent (slowerArrow);
    fasterArrow.onClick = [this] { stepSpeed (1); };
    addChildComponent (fasterArrow);
    headsButton.setClickingTogglesState (true);
    headsButton.setColour (juce::TextButton::buttonOnColourId, sage);
    headsButton.setColour (juce::TextButton::textColourOnId, background);
    headsButton.onClick = [this]
    {
        showDelayControls (delayMode());
        repaint();
    };
    addChildComponent (headsButton);
    for (int i = 0; i < (int) choiceButtons.size(); ++i)
    {
        choiceButtons[(size_t) i].setColour (juce::TextButton::buttonOnColourId, sage); // a switch that is on
        choiceButtons[(size_t) i].setColour (juce::TextButton::textColourOnId, background);
        choiceButtons[(size_t) i].onClick = [this, i]
        {
            const int index = buttonKnobs()[i];
            const auto& d = pedalInfo (type).knobs[index];
            if (isSwitch (d)) // no menu
                choose (index, stepIndex (d, proc.getPedal (position).k[(size_t) index]) == 1 ? 1 : 2);
            else
                showChoiceMenu (index);
        };
        addChildComponent (choiceButtons[(size_t) i]);
    }
    file.setExtensions ({ "nam" });
    file.setClearable (true);
    file.onFileChosen = [this] (const juce::File& f) { proc.setPedalFile (position, f); changed(); };
    file.onFileCleared = [this] { proc.setPedalFile (position, {}); changed(); };
    addChildComponent (file);
    languageChanged();
}

void PedalBox::languageChanged()
{
    tapButton.setButtonText (tr ("rig.tap"));
    headsButton.setButtonText (tr ("rig.heads"));
    slowerArrow.setTooltip (tr ("rig.rotary.slower"));
    fasterArrow.setTooltip (tr ("rig.rotary.faster"));
    repaint();
    for (auto& k : knobs)
        if (k != nullptr)
            k->repaint();
    file.repaint();
    refreshButtons();
}

int PedalBox::delayMode() const
{
    return stepIndex (pedalInfo (Delay).knobs[5], proc.getPedal (position).k[5]);
}

void PedalBox::showDelayControls (int mode)
{
    if (mode != shownMode) // a new mode closes the heads
        headsButton.setToggleState (false, juce::dontSendNotification);
    shownMode = mode;
    headsButton.setVisible (DelayPedal::hasHeads (mode));
    const bool heads = headsButton.getToggleState();
    for (int i = 0; i < 4; ++i)
        choiceButtons[(size_t) i].setVisible (! heads);
    choiceButtons[5].setVisible (! heads);
    for (int i : { 10, 11 })
        knob (i).setVisible (! heads);
    for (int i = DelayPedal::kVolumeKnob; i < DelayPedal::kPanKnob + DelayPedal::kDrumHeads; ++i)
        if (heads)
        {
            knob (i).setDefinition (pedalInfo (Delay).knobs[i]);
            knob (i).setVisible (true);
        }
        else if (knobs[(size_t) i] != nullptr)
            knobs[(size_t) i]->setVisible (false);
    resized();
}

PedalKnob& PedalBox::knob (int index)
{
    auto& k = knobs[(size_t) index];
    if (k == nullptr)
    {
        k = std::make_unique<PedalKnob> (proc, position, index);
        addChildComponent (*k);
    }
    return *k;
}

juce::Array<int> PedalBox::buttonKnobs() const
{
    if (type == GuitarSynth)
        return { kSynthChoice, kSynthChoice + 1, kSynthChoice + 2, kSynthChoice + 3, kSynthChoice + 4, kSynthChoice + 5 };
    if (isSliderEq (type))
        return { eq::kCount, eq::kCount + 1, eq::kCount + 2 };
    if (type == Delay)
        // mode, character (the drum has its own tone: its record head there), reverse, modulation, sync, mono
        return { 5, delayMode() == DelayPedal::kDrum ? DelayPedal::kRecordKnob : 7, 8, 9, 1, DelayPedal::kMonoKnob };
    if (type == Reverb)
        return { 0 };
    if (type == MultiDelay)
        return { 3, 6, 7 };
    if (type == MultibandDelay)
        return { 10, 11, 12, 13, 14 };
    return {};
}

/** The texts that depend on the values: choice buttons, subdivision and the dimmed Time knob. */
void PedalBox::refreshButtons()
{
    setTooltip (type != Empty && title().shortened ? word (pedalInfo (type).name) : juce::String());
    if (type == GuitarSynth)
    {
        static constexpr const char* filters[4] = { "LP 12", "LP 24", "BP", "HP" };
        const auto data = proc.getPedal (position);
        for (int i = 0; i < 6; ++i)
        {
            const int k = kSynthChoice + i;
            const auto& d = pedalInfo (GuitarSynth).knobs[k];
            const int index = stepIndex (d, data.k[(size_t) k]);
            const auto value = word (stepNames (d)[index]);
            auto& button = choiceButtons[(size_t) i];
            button.setButtonText (i == 1 ? tr ("rig.k.Sub") + " " + value : i == 2 ? juce::String (filters[index])
                                  : i == 3 ? "LFO " + value : value);
            button.setTooltip (tr ("rig.k." + juce::String (d.label)) + ": " + value);
        }
    }
    if (isSliderEq (type))
    {
        const auto data = proc.getPedal (position);
        const auto s = eq::read (type == BassEq, data.k.data());
        const auto plusMinus = [] (double db) { return juce::String::charToString (0xb1) + juce::String (juce::roundToInt (db)) + " dB"; };
        choiceButtons[0].setButtonText (tr ("rig.eq.bands").replace ("%1", juce::String (s.bands)));
        choiceButtons[1].setButtonText (tr ("rig.eq.range") + " " + plusMinus (s.range));
        choiceButtons[2].setButtonText (tr ("rig.eq.levelRange") + " " + plusMinus (s.levelRange));
        for (int i = 0; i < 3; ++i)
            choiceButtons[(size_t) i].setTooltip (tr ("rig.k." + juce::String (pedalInfo (type).knobs[eq::kCount + i].label)));
        eqPanel->refresh (data);
    }
    if (const int choice = typeKnob (type); choice >= 0)
    {
        const auto& d = pedalInfo (type).knobs[choice];
        const auto name = word (stepNames (d)[stepIndex (d, proc.getPedal (position).k[(size_t) choice])]);
        typeButton.setButtonText (name.upToFirstOccurrenceOf (" (", false, false));
        typeButton.setTooltip (tr ("rig.k." + juce::String (d.label)) + ": " + name);
    }
    if (type == Rotary)
    {
        const int step = stepIndex (pedalInfo (Rotary).knobs[0], proc.getPedal (position).k[0]);
        slowerArrow.setEnabled (step > 0); // not below Brake
        fasterArrow.setEnabled (step < 2); // not above Fast
        if (step != speedStep)
        {
            speedStep = step;
            repaint (kSpeedName);
        }
    }
    if (type == Delay || type == Reverb || type == MultiDelay || type == MultibandDelay)
    {
        const auto& info = pedalInfo (type);
        const auto data = proc.getPedal (position);
        const auto indices = buttonKnobs();
        const int mode = type == Delay ? stepIndex (info.knobs[5], data.k[5]) : 0;
        for (int i = 0; i < indices.size(); ++i)
        {
            const int index = indices[i];
            const auto& d = info.knobs[index];
            const int step = stepIndex (d, data.k[(size_t) index]);
            auto& button = choiceButtons[(size_t) i];
            if (isSwitch (d))
            {
                button.setButtonText (tr ("rig.k." + juce::String (d.label)));
                button.setToggleState (step == 1, juce::dontSendNotification);
            }
            else
            {
                button.setButtonText (word (stepNames (d)[step]));
                button.setTooltip (tr ("rig.k." + juce::String (d.label)));
            }
            // the machines have their own tone; only single and ping-pong play backwards
            const bool enabled = type != Delay
                                 || ((index != 7 || ! DelayPedal::isMachine (mode))
                                     && (index != 8 || mode == DelayPedal::kSingle || mode == DelayPedal::kPingPong)
                                     && (index != DelayPedal::kMonoKnob || stepIndex (info.knobs[9], data.k[9]) == 1));
            button.setEnabled (enabled);
            button.setAlpha (enabled ? 1.0f : 0.35f);
        }
        if (type == Delay)
        {
            if (mode != shownMode)
            {
                showDelayControls (mode);
                repaint();
            }
            const bool modOff = stepIndex (info.knobs[9], data.k[9]) == 0;
            knob (10).setDimmed (modOff);
            knob (11).setDimmed (modOff);
        }
        if (type == MultibandDelay)
            for (int i = 0; i < 3; ++i)
                knob (3 * i).setDimmed (stepIndex (info.knobs[10 + i], data.k[(size_t) (10 + i)]) > 0);
    }
    if (type == Delay)
    {
        const auto& info = pedalInfo (Delay);
        const auto data = proc.getPedal (position);
        const int index = stepIndex (info.knobs[6], data.k[6]);
        dsp::HostTempo tempo;
        tempo.bpm = proc.getHostBpm();
        const int ms = juce::roundToInt (1000.0 * DelayPedal::delaySeconds (data.k.data(), tempo));
        divisionButton.setButtonText (shortDivision (index));
        divisionButton.setTooltip (word (stepNames (info.knobs[6])[index]) + " = " + juce::String (ms) + " ms");
        knob (0).setDimmed (stepIndex (info.knobs[1], data.k[1]) == 1); // the host sets the beat
    }
}

juce::String PedalBox::getSpeedName() const
{
    return word (stepNames (pedalInfo (Rotary).knobs[0])[speedStep]);
}

void PedalBox::stepSpeed (int direction)
{
    const auto& d = pedalInfo (Rotary).knobs[0];
    const int step = juce::jlimit (0, 2, stepIndex (d, proc.getPedal (position).k[0]) + direction);
    proc.setKnob (position, 0, (float) step / d.max);
    refreshButtons();
    changed();
}

void PedalBox::refresh (bool showAdd)
{
    const auto data = proc.getPedal (position);
    if (data.type != type || showAdd != addVisible)
    {
        type = data.type;
        addVisible = showAdd;
        rebuild();
    }
    if (data.on != isOn)
    {
        isOn = data.on;
        repaint();
    }
    refreshButtons();
    if (type == NamPedal)
    {
        if (file.getFile() != data.file)
            file.setFile (data.file);
        const auto status = proc.getPedalFileStatus (position);
        file.setProblem (status == rig::SlotStatus::Missing ? gui::FilePicker::Problem::Missing
                         : status == rig::SlotStatus::Invalid ? gui::FilePicker::Problem::Invalid
                                                              : gui::FilePicker::Problem::None);
    }
    if (type == Tuner)
    {
        const float hz = data.on ? proc.getTunerHz (position) : 0.0f;
        const float ref = knobValue (pedalInfo (Tuner).knobs[0], data.k[0]);
        if (hz != tunerHz || ref != reference)
        {
            tunerHz = hz;
            reference = ref;
            repaint();
        }
    }
}

void PedalBox::rebuild()
{
    const auto& info = pedalInfo (type);
    const bool used = type != Empty, synth = type == GuitarSynth;
    footswitch.setVisible (used);
    remove.setVisible (used);
    tapButton.setVisible (type == Delay || type == MultiDelay || type == GrainDelay);
    divisionButton.setVisible (type == Delay);
    typeButton.setVisible (typeKnob (type) >= 0);
    slowerArrow.setVisible (type == Rotary);
    fasterArrow.setVisible (type == Rotary);
    headsButton.setVisible (false); // showDelayControls()
    headsButton.setToggleState (false, juce::dontSendNotification);
    shownMode = -1;
    for (int i = 0; i < (int) choiceButtons.size(); ++i)
        {
        auto& button = choiceButtons[(size_t) i];
        button.setVisible (i < buttonKnobs().size());
        button.setEnabled (true);
        button.setAlpha (1.0f);
        button.setToggleState (false, juce::dontSendNotification);
        button.setTooltip ({});
    }
    if (isSliderEq (type) && eqPanel == nullptr)
    {
        eqPanel = std::make_unique<EqPanel> (proc, position);
        eqPanel->onReadout = [this] { repaint (0, 0, getWidth(), 22); };
        addChildComponent (*eqPanel);
    }
    if (eqPanel != nullptr)
        eqPanel->setVisible (isSliderEq (type));
    file.setVisible (type == NamPedal);
    for (auto& k : knobs)
        if (k != nullptr)
        {
            k->setVisible (false);
            k->setDimmed (false);
        }
    // the delay's subdivision is on a button, the synth's waves and targets too
    const int shown = isSliderEq (type) ? 0 : synth ? kSynthChoice : info.numKnobs;
    const auto onButtons = buttonKnobs();
    for (int i = 0; i < juce::jmin (shown, info.numKnobs); ++i)
    {
        // on a button, on the arrows; the subdivision of the delay has its own button
        if (i == typeKnob (type) || (type == Rotary && i == 0) || onButtons.contains (i))
            continue;
        // the delay: division and record head are buttons, the drum heads have their own view
        if (type == Delay && (i == 6 || i == 7 || i >= DelayPedal::kRecordKnob))
            continue;
        knob (i).setDefinition (info.knobs[i]);
        knob (i).setVisible (true);
    }
    resized();
    repaint();
}

void PedalBox::resized()
{
    remove.setBounds (getWidth() - 19, 3, 16, 16);
    // a transistor or tube choice takes the left of the row: its footswitch moves aside
    footswitch.setBounds (typeKnob (type) >= 0 ? getWidth() - 42 : getWidth() / 2 - 18, 162, 36, 34);
    typeButton.setBounds (5, 170, type == SustainFuzz ? 68 : 64, 20);
    slowerArrow.setBounds (kSpeedName.getX() - 34, kSpeedName.getY(), 30, kSpeedName.getHeight());
    fasterArrow.setBounds (kSpeedName.getRight() + 4, kSpeedName.getY(), 30, kSpeedName.getHeight());
    tapButton.setBounds (getWidth() - 36, 170, 32, 20);
    divisionButton.setBounds (2, 170, 36, 20);
    headsButton.setBounds (getWidth() / 2 + 20, 170, getWidth() / 2 - 58, 20); // between footswitch and TAP
    if (isSliderEq (type))
    {
        choiceButtons[0].setBounds (4, 172, 92, 17);
        choiceButtons[1].setBounds (getWidth() - 96, 163, 92, 17);
        choiceButtons[2].setBounds (getWidth() - 96, 181, 92, 17);
    }
    else
    {
        // the synth: Mode, Wave, Sub wave at the left, Input, Filter, LFO at the right
        static constexpr int row[6] = { 1, 2, 1, 2, 0, 0 }, side[6] = { 0, 0, 1, 1, 0, 1 };
        for (int i = 0; i < 6; ++i)
            choiceButtons[(size_t) i].setBounds (side[i] == 0 ? 4 : getWidth() - 96, 154 + row[i] * 15, 92, 14);
    }
    auto place = [this] (int index, int x, int y, int w, int h)
    {
        if (auto& k = knobs[(size_t) index])
            k->setBounds (x, y, w, h);
    };
    if (eqPanel != nullptr)
        eqPanel->setBounds (0, 22, getWidth(), 139);
    file.setBounds (4, 126, getWidth() - 8, 24);
    if (type == Rotary) // five knobs, four centred below them
    {
        const int w = (getWidth() - 4) / 5;
        for (int cell = 0; cell < 9; ++cell) // knobs 1..9
            if (auto& k = knobs[(size_t) cell + 1])
                k->setBounds (cell < 5 ? 2 + cell * w : getWidth() / 2 - 2 * w + (cell - 5) * w, cell < 5 ? 26 : 71, w, 45);
        return;
    }
    if (type == Delay) // two places: a row of knobs, the menus at the left, the modulation at the right
    {
        const int w = (getWidth() - 4) / 4;
        for (int i = 0; i < 4; ++i)
            place (i == 0 ? 0 : i + 1, 2 + i * w, 26, w, 45);
        choiceButtons[0].setBounds (6, 84, 100, 18);  // mode
        choiceButtons[1].setBounds (6, 116, 100, 18); // character
        choiceButtons[2].setBounds (6, 140, 100, 18); // reverse
        choiceButtons[3].setBounds (116, 76, getWidth() - 162, 18);
        choiceButtons[5].setBounds (getWidth() - 44, 76, 34, 18); // mono modulation
        place (10, 118, 102, 54, 45);
        place (11, 172, 102, 54, 45);
        choiceButtons[4].setBounds (42, 170, 46, 20); // sync, beside the division
        for (int h = 0; h < DelayPedal::kDrumHeads; ++h) // the heads view: volume above, pan below
        {
            place (DelayPedal::kVolumeKnob + h, 2 + h * w, 71, w, 45);
            place (DelayPedal::kPanKnob + h, 2 + h * w, 116, w, 45);
        }
        return;
    }
    if (type == Reverb) // the type needs the whole width for its names
    {
        choiceButtons[0].setBounds (4, 40, getWidth() - 8, 20);
        place (1, 2, 71, (getWidth() - 4) / 2, 45);
        place (2, 2 + (getWidth() - 4) / 2, 71, (getWidth() - 4) / 2, 45);
        place (3, getWidth() / 2 - 27, 116, 54, 45);
        return;
    }
    if (type == MultiDelay) // the last cell of the grid holds pattern, character and ping-pong
    {
        place (0, 2, 26, 46, 45);
        place (1, 56, 26, 46, 45);
        place (2, 2, 71, 46, 45);
        place (4, 56, 71, 46, 45);
        place (5, 2, 116, 46, 45);
        for (int i = 0; i < 3; ++i)
            choiceButtons[(size_t) i].setBounds (46, 117 + i * 15, getWidth() - 49, 14);
        return;
    }
    if (type == MultibandDelay) // one row per band, then mix and the switches
    {
        for (int band = 0; band < 3; ++band)
        {
            for (int i = 0; i < 3; ++i)
                place (3 * band + i, 30 + i * 36, 26 + band * 45, 36, 45);
            choiceButtons[(size_t) band].setBounds (139, 39 + band * 45, 30, 18);
        }
        place (9, 175, 56, 50, 45);
        choiceButtons[3].setBounds (171, 120, getWidth() - 174, 18);
        choiceButtons[4].setBounds (171, 141, getWidth() - 174, 18);
        return;
    }
    const bool synth = type == GuitarSynth;
    // the NAM pedal leaves the last row to its file: three narrower columns
    const int columns = synth ? 5 : type == NamPedal ? 3 : 2;
    const int w = (getWidth() - 4) / columns;
    for (int i = 0, cell = 0; i < (synth ? kSynthChoice : 7); ++i)
    {
        const int index = synth ? kSynthOrder[i] : i;
        if (! synth && index == typeKnob (type)) // shown on the button: no hole in the grid
            continue;
        if (auto& k = knobs[(size_t) index])
            k->setBounds (2 + (cell % columns) * w, (synth ? 21 : 26) + (cell / columns) * (synth ? 44 : 45), w, synth ? 44 : 45);
        ++cell;
    }
}

PedalBox::Title PedalBox::title() const
{
    Title t;
    const auto name = juce::String (pedalInfo (type).name);
    t.text = word (name);
    t.area = { 18, 3, getWidth() - 38, 18 };
    const auto fits = [&t]
    {
        for (float size = 12.0f; size >= 9.5f; size -= 0.5f)
        {
            t.font = juce::Font (size, juce::Font::bold);
            if (t.font.getStringWidthFloat (t.text) * kTitleSqueeze <= (float) t.area.getWidth())
                return true;
        }
        return false;
    };
    if (! fits() && core::Translations::get().contains ("rig.title." + name))
    {
        t.text = tr ("rig.title." + name);
        t.shortened = true;
        fits();
    }
    return t;
}

void PedalBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    if (type == Empty)
    {
        g.setColour (addVisible ? panelRaised : panel);
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (dragOver ? juce::Colours::white : border.brighter (addVisible ? 0.35f : 0.0f));
        g.drawRoundedRectangle (r, 9.0f, 1.0f);
        if (addVisible)
        {
            g.setColour (textDim);
            g.fillRect (getWidth() / 2 - 12, 87, 24, 3);
            g.fillRect (getWidth() / 2 - 2, 77, 4, 23);
            fitted (g, tr ("rig.add"), { 4, 110, getWidth() - 8, 16 }, 11.0f, textDim);
        }
        return;
    }
    const auto& info = pedalInfo (type);
    const auto colour = categoryColour (info.category);
    g.setColour (isOn ? colour : colour.withMultipliedSaturation (0.45f).darker (0.25f));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (dragOver ? juce::Colours::white : colour.brighter (0.35f));
    g.drawRoundedRectangle (r, 9.0f, 1.2f);

    g.setColour (isOn ? juce::Colour (0xffff4a3d) : juce::Colour (0xff4a2320));
    g.fillEllipse (7.0f, 7.0f, 8.0f, 8.0f);
    const auto readout = eqPanel != nullptr && isSliderEq (type) ? eqPanel->getReadout() : juce::String();
    if (readout.isNotEmpty())
        fitted (g, readout, { 18, 3, getWidth() - 38, 18 }, 12.0f, text, true);
    else
    {
        const auto shown = title();
        g.setColour (text);
        g.setFont (shown.font);
        g.drawFittedText (shown.text, shown.area, juce::Justification::centred, 1, kTitleSqueeze);
    }

    if (type == Delay && ! headsButton.getToggleState()) // captions of the menus, frame of the modulation group
    {
        fitted (g, tr ("rig.k.Mode"), { 6, 72, 100, 12 }, 10.0f, text);
        fitted (g, tr (shownMode == DelayPedal::kDrum ? "rig.k.Record Head" : "rig.k.Character"), { 6, 104, 100, 12 }, 10.0f, text);
        g.setColour (text.withAlpha (0.3f));
        g.drawRoundedRectangle (112.0f, 72.0f, (float) getWidth() - 118.0f, 86.0f, 5.0f, 1.0f);
    }
    if (type == Reverb)
        fitted (g, tr ("rig.k.Type"), { 6, 27, getWidth() - 12, 12 }, 10.0f, text);
    if (type == MultibandDelay)
        for (int band = 0; band < 3; ++band)
            fitted (g, tr ("rig.band." + juce::String (band)), { 3, 40 + band * 45, 27, 16 }, 10.0f, text, true);

    if (type == Rotary)
    {
        g.setColour (juce::Colour (0xff17191d));
        g.fillRoundedRectangle (kSpeedName.toFloat(), 4.0f);
        fitted (g, getSpeedName(), kSpeedName, 14.0f, text, true);
    }

    if (type == Tuner)
    {
        juce::String note = "-";
        float cents = 0.0f;
        if (tunerHz > 0.0f)
        {
            static constexpr const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const double midi = 69.0 + 12.0 * std::log2 (tunerHz / reference);
            const int n = juce::roundToInt (midi);
            cents = (float) (100.0 * (midi - n));
            note = juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
        }
        fitted (g, note, { 4, 76, getWidth() - 8, 36 }, 30.0f, tunerHz > 0.0f && std::abs (cents) < 4.0f ? sage : text, true);
        const juce::Rectangle<float> bar (10.0f, 120.0f, (float) getWidth() - 20.0f, 6.0f);
        g.setColour (background);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (textDim);
        g.fillRect (bar.getCentreX() - 0.5f, bar.getY() - 3.0f, 1.0f, 12.0f);
        if (tunerHz > 0.0f)
        {
            g.setColour (std::abs (cents) < 4.0f ? sage : copper);
            g.fillEllipse (bar.getCentreX() + cents / 50.0f * (bar.getWidth() * 0.5f - 4.0f) - 4.0f, bar.getY() - 1.0f, 8.0f, 8.0f);
        }
        fitted (g, tunerHz > 0.0f ? juce::String (tunerHz, 1) + " Hz" : tr ("rig.noNote"), { 4, 134, getWidth() - 8, 14 }, 10.0f, textDim.brighter (0.4f));
    }
}

void PedalBox::addTypes (juce::PopupMenu& menu) const
{
    for (int c = (int) Category::Utility; c <= (int) Category::Nam; ++c)
    {
        juce::PopupMenu group;
        bool current = false;
        std::vector<int> types;
        if ((Category) c == Category::Filter)
            types = { GuitarEq, BassEq };
        if ((Category) c == Category::Drive) // related sounds side by side
            types = { Boost, TrebleBooster, Overdrive, ClearDrive, RawDrive, TubeDrive, Distortion, RawDist, HighGain,
                      Fuzz, TransistorFuzz, SustainFuzz, OctaveFuzz, BassDrive, Preamp, TapeSat, BitCrusher, Feedbacker };
        else if ((Category) c == Category::Time) // the delays first, then the reverbs
            types = { Delay, MultiDelay, GrainDelay, MultibandDelay, Reverb, Shimmer, Stutter };
        else
            for (int t = 1; t < kNumPedalTypes; ++t)
                if (pedalInfo (t).category == (Category) c && ! isSliderEq (t))
                    types.push_back (t);
        for (int t : types)
        {
            group.addItem (t, word (pedalInfo (t).name), true, t == type);
            current = current || t == type;
        }
        menu.addSubMenu (tr (categoryKey ((Category) c)), group, true, nullptr, current);
    }
}

void PedalBox::showMenu()
{
    enum { kLeft = 100, kRight, kOther, kRemove };
    juce::PopupMenu menu;
    if (type == Empty)
        addTypes (menu);
    else
    {
        const int place = position % kPlaces;
        menu.addItem (kLeft, tr ("rig.menu.left"), place > 0 && proc.getPedal (position - 1).type != Empty);
        menu.addItem (kRight, tr ("rig.menu.right"), place < kPlaces - 1 && proc.getPedal (position + 1).type != Empty);
        menu.addItem (kOther, tr (position < kPlaces ? "rig.menu.toLoop" : "rig.menu.toPre"));
        juce::PopupMenu replace;
        addTypes (replace);
        menu.addSubMenu (tr ("rig.menu.replace"), replace);
        menu.addItem (kRemove, tr ("rig.menu.remove"));
    }
    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<PedalBox> self (this);
    menu.showMenuAsync (menuOptions (*this), [self] (int result)
    {
        if (self == nullptr || result == 0)
            return;
        auto& box = *self;
        bool fits = true, added = false;
        if (result == kLeft)
            box.proc.movePedalBy (box.position, -1);
        else if (result == kRight)
            box.proc.movePedalBy (box.position, 1);
        else if (result == kOther)
            fits = box.proc.moveToOtherSection (box.position);
        else if (result == kRemove)
            box.proc.removePedal (box.position);
        else
            added = fits = box.proc.insertPedal (box.position, result);
        box.changed();
        if (added && box.onInserted)
            box.onInserted (box.position);
        if (! fits && box.onNoRoom)
            box.onNoRoom();
    });
}

void PedalBox::showChoiceMenu (int index)
{
    const auto& d = pedalInfo (type).knobs[index];
    const auto names = stepNames (d);
    const int current = stepIndex (d, proc.getPedal (position).k[(size_t) index]);
    const bool range = isSliderEq (type) && index != eq::kCount;
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("rig.k." + juce::String (d.label)));
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, range ? juce::String::charToString (0xb1) + names[i] + " dB" : word (names[i]), true, i == current);
    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<PedalBox> self (this);
    menu.showMenuAsync (menuOptions (typeKnob (type) >= 0 ? typeButton : choiceButtons[(size_t) buttonKnobs().indexOf (index)]).withMaximumNumColumns (1),
                        [self, index] (int result)
    {
        if (self != nullptr && result != 0)
            self->choose (index, result);
    });
}

void PedalBox::choose (int index, int result)
{
    if (isSliderEq (type) && index == eq::kCount)
        proc.setEqBands (position, eq::kMinBands + result - 1);
    else
        proc.setKnob (position, index, (float) (result - 1) / pedalInfo (type).knobs[index].max);
    changed();
}

void PedalBox::showDivisionMenu()
{
    const auto& d = pedalInfo (Delay).knobs[6];
    const auto names = stepNames (d);
    const int current = stepIndex (d, proc.getPedal (position).k[6]);
    juce::PopupMenu menu;
    for (int kind = 0; kind < 3; ++kind) // one column each: straight, dotted, triplet
    {
        if (kind > 0)
            menu.addColumnBreak();
        for (int i = kind; i < names.size(); i += 3)
            menu.addItem (i + 1, word (names[i]), true, i == current);
    }
    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<PedalBox> self (this);
    menu.showMenuAsync (menuOptions (divisionButton), [self, max = d.max] (int result)
    {
        if (self == nullptr || result == 0)
            return;
        self->proc.setKnob (self->position, 6, (float) (result - 1) / max);
        self->changed();
    });
}

void PedalBox::mouseUp (const juce::MouseEvent& e)
{
    if (e.originalComponent != this || e.mouseWasDraggedSinceMouseDown())
        return;
    if (e.mods.isPopupMenu() || (type == Empty && addVisible))
        showMenu();
}

void PedalBox::mouseDrag (const juce::MouseEvent& e)
{
    if (e.originalComponent != this || type == Empty || e.getDistanceFromDragStart() < 6)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
            container->startDragging (kDrag + juce::String (position), this);
}

bool PedalBox::isInterestedInDragSource (const SourceDetails& d) { return d.description.toString().startsWith (kDrag); }
void PedalBox::itemDragEnter (const SourceDetails&) { dragOver = true; repaint(); }
void PedalBox::itemDragExit (const SourceDetails&) { dragOver = false; repaint(); }

void PedalBox::itemDropped (const SourceDetails& d)
{
    dragOver = false;
    repaint();
    const int from = d.description.toString().substring (kDrag.length()).getIntValue();
    const bool refused = ! proc.movePedal (from, position) && from != position && proc.getPedal (from).type != Empty;
    changed();
    if (refused && onNoRoom)
        onNoRoom();
}

void PedalBox::tap (double timeMs)
{
    if (numTaps > 0 && timeMs - taps[numTaps - 1] > 2500.0)
        numTaps = 0;
    if (numTaps == 4)
    {
        std::copy (taps + 1, taps + 4, taps);
        numTaps = 3;
    }
    taps[numTaps++] = timeMs;
    if (numTaps < 2)
        return;
    const auto& time = pedalInfo (type > Empty ? type : (int) Delay).knobs[0];
    proc.setKnob (position, 0, knobPosition (time, (float) ((taps[numTaps - 1] - taps[0]) / (numTaps - 1))));
    proc.setKnob (position, 1, 0.0f); // sync off (the delay: the tapped beat)
}
} // namespace ofx::rigchain
