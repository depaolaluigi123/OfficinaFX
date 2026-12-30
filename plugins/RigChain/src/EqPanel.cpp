// OfficinaFX Rig Chain - the sliders and frequency fields of an equaliser pedal. GPLv3.
#include "EqPanel.h"

#include <ofx/core/Translations.h>
#include <ofx/gui/Theme.h>

namespace ofx::rigchain
{
using namespace gui::theme;

namespace
{
const juce::Colour kAccent { 0xffd9a44a }; // the sliders of the equalisers
constexpr int kSliderHeight = 108, kBandsLeft = 6, kBandsRight = 196, kLevelLeft = 200;

juce::String dbText (double v)
{
    return std::abs (v) < 0.05 ? juce::String ("0") : (v > 0.0 ? "+" : "") + juce::String (v, 1);
}
} // namespace

// ---------------------------------------------------------------- frequency
FrequencyField::FrequencyField (juce::RangedAudioParameter& p, const KnobDef& d)
    : def (d), attachment (p, [this] (float v)
      {
          value = v;
          repaint();
          if (onChange)
              onChange();
      })
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    attachment.sendInitialUpdate();
}

juce::String FrequencyField::format (double hz)
{
    if (hz < 999.5)
        return juce::String (juce::roundToInt (hz));
    const double k = hz / 1000.0;
    const int tenths = juce::roundToInt (10.0 * k);
    return (tenths % 10 == 0 ? juce::String (tenths / 10) : juce::String (tenths / 10.0, 1)) + "k";
}

void FrequencyField::setDefault (double hz)
{
    if (fallback != hz)
    {
        fallback = hz;
        repaint();
    }
}

bool FrequencyField::isCustom() const { return knobValue (def, value) > 0.0f; }
double FrequencyField::getHz() const { return isCustom() ? (double) knobValue (def, value) : fallback; }
juce::String FrequencyField::getText() const { return format (getHz()); }

void FrequencyField::applyText (const juce::String& typed)
{
    const auto t = gui::ValueEntry::clean (typed).toLowerCase();
    if (t.startsWith ("auto"))
    {
        attachment.setValueAsCompleteGesture (0.0f);
        return;
    }
    if (t == getText().toLowerCase() || ! t.containsAnyOf ("0123456789"))
        return;
    const double hz = t.getDoubleValue() * (t.containsChar ('k') ? 1000.0 : 1.0);
    if (hz > 0.0)
        attachment.setValueAsCompleteGesture (position (hz));
}

void FrequencyField::paint (juce::Graphics& g)
{
    g.setColour (isCustom() ? kAccent : isMouseOverOrDragging() ? juce::Colours::white : text);
    g.setFont (juce::Font (10.0f));
    g.drawFittedText (getText(), getLocalBounds(), juce::Justification::centred, 1, 0.8f);
}

void FrequencyField::mouseDown (const juce::MouseEvent& e)
{
    rightPress = e.mods.isRightButtonDown();
    dragging = false;
    if (rightPress)
    {
        entry.open (*this, getLocalBounds(), getText(), kAccent, [this] (const juce::String& t) { applyText (t); });
        return;
    }
    dragNorm = position (getHz());
    lastY = e.position.y;
}

void FrequencyField::mouseDrag (const juce::MouseEvent& e)
{
    if (rightPress)
        return;
    if (! dragging)
    {
        if (e.getDistanceFromDragStart() < 2)
            return;
        dragging = true;
        attachment.beginGesture();
    }
    const float pixels = e.mods.isCtrlDown() || e.mods.isShiftDown() ? 2000.0f : 300.0f;
    dragNorm = juce::jlimit (position (20.0), 1.0f, dragNorm + (lastY - e.position.y) / pixels);
    lastY = e.position.y;
    attachment.setValueAsPartOfGesture (dragNorm);
}

void FrequencyField::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        attachment.endGesture();
    dragging = false;
}

void FrequencyField::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! rightPress)
        attachment.setValueAsCompleteGesture (0.0f);
}

void FrequencyField::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (w.deltaY != 0.0f)
        attachment.setValueAsCompleteGesture (juce::jlimit (position (20.0), 1.0f, position (getHz()) + (w.deltaY > 0.0f ? 0.005f : -0.005f)));
}

// ---------------------------------------------------------------- panel
EqPanel::EqPanel (RigChainProcessor& proc, int place)
{
    for (int i = 0; i <= eq::kBands; ++i)
    {
        const int knob = i < eq::kBands ? eq::kGain + i : eq::kLevel;
        auto& slider = *(sliders[(size_t) i] = std::make_unique<gui::ValueSlider>());
        slider.setSliderStyle (juce::Slider::LinearVertical);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        slider.setColour (juce::Slider::thumbColourId, kAccent);
        slider.setColour (juce::Slider::trackColourId, kAccent.withAlpha (0.6f));
        slider.setColour (juce::Slider::backgroundColourId, background);
        slider.textFromValueFunction = [] (double v) { return dbText (v); };
        slider.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue(); };
        slider.setRange (-12.0, 12.0, 0.1);
        slider.setDoubleClickReturnValue (true, 0.0);
        addChildComponent (slider);
        slider.addMouseListener (this, false);

        auto& param = *proc.getState().getParameter (ids::knob (place, knob));
        attachments[(size_t) i] = std::make_unique<juce::ParameterAttachment> (param, [this, &slider] (float v)
        {
            slider.setValue (eq::gainDb (v), juce::dontSendNotification);
            updateReadout();
        });
        auto* attachment = attachments[(size_t) i].get();
        slider.onDragStart = [attachment] { attachment->beginGesture(); };
        slider.onDragEnd = [attachment] { attachment->endGesture(); };
        slider.onValueChange = [this, &slider, attachment]
        {
            attachment->setValueAsPartOfGesture (eq::gainPosition (slider.getValue()));
            updateReadout();
        };
        attachment->sendInitialUpdate();
    }
    for (int b = 0; b < eq::kBands; ++b)
    {
        fields[(size_t) b] = std::make_unique<FrequencyField> (*proc.getState().getParameter (ids::knob (place, eq::kFreq + b)),
                                                               pedalInfo (GuitarEq).knobs[eq::kFreq + b]);
        fields[(size_t) b]->onChange = [this] { updateReadout(); };
        addChildComponent (*fields[(size_t) b]);
        fields[(size_t) b]->addMouseListener (this, false);
    }
    sliders[eq::kBands]->setVisible (true);
}

void EqPanel::refresh (const PedalData& d)
{
    const bool bass = d.type == BassEq;
    const auto s = eq::read (bass, d.k.data());
    const bool moved = s.bands != bands;
    if (moved || d.type != shownType)
    {
        bands = s.bands;
        shownType = d.type;
        for (int b = 0; b < eq::kBands; ++b)
        {
            sliders[(size_t) b]->setVisible (b < bands);
            fields[(size_t) b]->setVisible (b < bands);
            fields[(size_t) b]->setDefault (eq::defaultHz (bass, bands, b));
        }
        resized();
        repaint();
    }
    const auto limit = [this, &d] (int i, double r)
    {
        sliders[(size_t) i]->setRange (-r, r, 0.1);
        sliders[(size_t) i]->setValue (eq::gainDb (d.k[(size_t) (i < eq::kBands ? eq::kGain + i : eq::kLevel)]), juce::dontSendNotification);
    };
    if (s.range != range)
    {
        range = s.range;
        for (int b = 0; b < eq::kBands; ++b)
            limit (b, range);
    }
    if (s.levelRange != levelRange)
    {
        levelRange = s.levelRange;
        limit (eq::kBands, levelRange);
    }
    updateReadout();
}

juce::Rectangle<int> EqPanel::column (int band) const
{
    // few bands: wider columns, kept together in the middle
    const float room = (float) (kBandsRight - kBandsLeft), w = juce::jmin (36.0f, room / (float) juce::jmax (1, bands));
    const float left = (float) kBandsLeft + 0.5f * (room - w * (float) bands);
    const int x0 = juce::roundToInt (left + w * (float) band), x1 = juce::roundToInt (left + w * (float) (band + 1));
    return { x0, 2, x1 - x0, kSliderHeight };
}

void EqPanel::resized()
{
    for (int b = 0; b < bands; ++b)
    {
        const auto c = column (b);
        sliders[(size_t) b]->setBounds (c);
        // narrow columns: the frequencies take turns on two lines, so that each has room for its digits
        const bool two = c.getWidth() < 30;
        const int width = two ? juce::jmin (2 * c.getWidth(), 36, 2 * c.getCentreX(), 2 * (kLevelLeft - 2 - c.getCentreX()))
                              : c.getWidth();
        fields[(size_t) b]->setBounds (c.getCentreX() - width / 2, c.getBottom() + (two && b % 2 != 0 ? 14 : 1), width, 13);
    }
    sliders[eq::kBands]->setBounds (kLevelLeft + 4, 2, 22, kSliderHeight);
}

void EqPanel::paint (juce::Graphics& g)
{
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.fillRoundedRectangle (4.0f, 0.0f, (float) getWidth() - 8.0f, (float) kSliderHeight + 30.0f, 5.0f);
    g.setColour (textDim.withAlpha (0.35f));
    const int zero = 2 + kSliderHeight / 2;
    g.drawHorizontalLine (zero, (float) kBandsLeft, (float) kBandsRight);
    g.drawHorizontalLine (zero, (float) kLevelLeft + 4.0f, (float) kLevelLeft + 26.0f);
    g.drawVerticalLine (kLevelLeft - 1, 4.0f, (float) kSliderHeight + 24.0f);
    g.setColour (text);
    g.setFont (juce::Font (9.5f));
    g.drawFittedText (tr ("rig.amp.level"), kLevelLeft, kSliderHeight + 3, 30, 13, juce::Justification::centred, 1, 0.8f);
}

void EqPanel::updateReadout()
{
    juce::String now;
    const auto active = [] (juce::Component& c) { return c.isMouseOverOrDragging(); };
    for (int b = 0; b < bands && now.isEmpty(); ++b)
        if (active (*sliders[(size_t) b]) || active (*fields[(size_t) b]))
            now = juce::String (juce::roundToInt (fields[(size_t) b]->getHz())) + " Hz   "
                  + dbText (sliders[(size_t) b]->getValue()) + " dB";
    if (now.isEmpty() && sliders[eq::kBands] != nullptr && active (*sliders[eq::kBands]))
        now = tr ("rig.amp.level") + "   " + dbText (sliders[eq::kBands]->getValue()) + " dB";
    if (now != readout)
    {
        readout = now;
        if (onReadout)
            onReadout();
    }
}

void EqPanel::mouseEnter (const juce::MouseEvent&) { updateReadout(); }
void EqPanel::mouseExit (const juce::MouseEvent&) { updateReadout(); }
void EqPanel::mouseDrag (const juce::MouseEvent&) { updateReadout(); }
} // namespace ofx::rigchain
