// OfficinaFX - vector controls shared (by copy) between the stepped-EQ plugins. GPLv3.
// Stepped / continuous dial, switch, segmented selector and a response curve view. All text goes through ofx::tr.
#pragma once

#include <ofx/core/Translations.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>
#include <ofx/gui/ValueEntry.h>

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

namespace ofx::uikit
{
namespace th = ofx::gui::theme;

inline juce::Point<float> onCircle (juce::Point<float> c, float r, float angle) noexcept
{
    return { c.x + r * std::sin (angle), c.y - r * std::cos (angle) };
}

/** Rotary control bound to a (float) parameter. With `steps` > 0 the parameter is a list index (0..steps-1) and
    the dial clicks from detent to detent with a tick for every position. Optional engraved scale labels. */
class DialKnob : public juce::Component, private ofx::gui::LanguageAware
{
public:
    struct Look
    {
        bool knurl = false;        // serrated edge on the cap
        bool arc = true;           // value arc around the dial
        bool bipolar = false;      // arc grows from the centre
        float capScale = 0.66f;    // cap diameter relative to the dial
        juce::Colour cap = th::panelRaised;
    };

    DialKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& labelKey,
              juce::Colour accentColour, int numSteps = 0)
        : param (state.getParameter (paramId)), key (labelKey), accent (accentColour), steps (numSteps)
    {
        jassert (param != nullptr);
        attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { value = v; repaint(); });
        attachment->sendInitialUpdate();
    }

    Look look;
    std::function<float (float)> snap;               ///< optional: maps the real value to its allowed value
    std::function<bool()> isDisabled;                ///< optional: draw dimmed
    std::vector<juce::String> scale;                 ///< optional engraved labels, one per tick position
    int scaleTicks = 0;                              ///< with continuous knobs: number of engraved ticks
    bool showValue = true;

    void setAccent (juce::Colour c) { accent = c; repaint(); }

    void paint (juce::Graphics& g) override
    {
        using namespace th;
        auto b = getLocalBounds().toFloat();
        const float labelH = key.isEmpty() ? 0.0f : 14.0f, valueH = showValue ? 15.0f : 0.0f;
        const float dim = isDisabled && isDisabled() ? 0.4f : 1.0f;
        if (labelH > 0.0f)
        {
            g.setColour (textDim.withMultipliedAlpha (dim + 0.4f));
            g.setFont (juce::Font (10.5f, juce::Font::bold));
            g.drawText (ofx::tr (key).toUpperCase(), b.removeFromTop (labelH).toNearestInt(), juce::Justification::centred, true);
        }
        auto vb = b.removeFromBottom (valueH);
        if (showValue)
        {
            g.setColour (text.withMultipliedAlpha (dim));
            g.setFont (juce::Font (11.0f));
            g.drawText (valueText(), vb.toNearestInt(), juce::Justification::centred, true);
        }
        const float size = std::min (b.getWidth(), b.getHeight());
        const auto c = b.getCentre();
        const float labelsRoom = (! scale.empty() || scaleTicks > 0) ? 12.0f : 4.0f;
        const float R = std::max (8.0f, size * 0.5f - labelsRoom);
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        const float pos = normalised();
        const float ang = a0 + pos * (a1 - a0);

        // engraved ticks / numbers
        const int ticks = steps > 1 ? steps : scaleTicks;
        for (int i = 0; i < ticks; ++i)
        {
            const float t = ticks > 1 ? (float) i / (float) (ticks - 1) : 0.0f;
            const float a = a0 + t * (a1 - a0);
            const bool active = steps > 1 && std::abs (t - pos) < 0.5f / (float) (ticks - 1);
            g.setColour (active ? accent : textDim.withAlpha (0.7f * dim));
            g.drawLine (juce::Line<float> (onCircle (c, R + 1.5f, a), onCircle (c, R + 4.5f, a)), active ? 2.0f : 1.2f);
            if (i < (int) scale.size() && scale[(size_t) i].isNotEmpty())
            {
                g.setFont (juce::Font (8.5f));
                g.setColour (active ? text : textDim.withAlpha (dim));
                const auto p = onCircle (c, R + 9.5f, a);
                g.drawText (scale[(size_t) i], juce::Rectangle<float> (22.0f, 10.0f).withCentre (p).toNearestInt(),
                            juce::Justification::centred, false);
            }
        }

        // track and value arc
        if (look.arc)
        {
            juce::Path track;
            track.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a1, true);
            g.setColour (border.brighter (0.1f));
            g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path arc;
            const float from = look.bipolar ? a0 + 0.5f * (a1 - a0) : a0;
            arc.addCentredArc (c.x, c.y, R, R, 0.0f, std::min (from, ang), std::max (from, ang), true);
            g.setColour (accent.withMultipliedAlpha (dim));
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // cap
        const float cr = R * look.capScale + (look.arc ? 0.0f : R * 0.25f);
        juce::Path cap;
        if (look.knurl)
        {
            const int n = 26;
            for (int i = 0; i < n; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n;
                const float r = cr * (i % 2 == 0 ? 1.0f : 0.93f);
                const auto p = onCircle (c, r, a);
                if (i == 0) cap.startNewSubPath (p); else cap.lineTo (p);
            }
            cap.closeSubPath();
        }
        else
            cap.addEllipse (c.x - cr, c.y - cr, 2.0f * cr, 2.0f * cr);
        g.setGradientFill (juce::ColourGradient (look.cap.brighter (0.25f), c.x - cr * 0.5f, c.y - cr * 0.7f,
                                                 look.cap.darker (0.4f), c.x + cr * 0.6f, c.y + cr * 0.8f, false));
        g.fillPath (cap);
        g.setColour (border.brighter (0.2f));
        g.strokePath (cap, juce::PathStrokeType (1.0f));
        g.setColour (text.withMultipliedAlpha (dim));
        g.drawLine (juce::Line<float> (onCircle (c, cr * 0.28f, ang), onCircle (c, cr * 0.92f, ang)), 2.4f);
    }

    /** Opens the text field to type the value (what the right click does). */
    void openEntry()
    {
        entry.open (*this, showValue ? getLocalBounds().removeFromBottom (15) : getLocalBounds(), valueText(), accent,
                    [this] (const juce::String& t) { applyText (t); });
    }

    /** Sets the value from a typed text; meaningless text is ignored. */
    void applyText (const juce::String& typed)
    {
        const auto t = ofx::gui::ValueEntry::clean (typed);
        const float n = param->getValueForText (t);
        if (t == valueText() || ! ofx::gui::ValueEntry::isMeaningful (t, param->getText (n, 16)))
            return;
        const float real = param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n));
        attachment->setValueAsCompleteGesture (clampSnap (steps > 1 ? std::round (real) : real));
    }

    ofx::gui::ValueEntry& getEntry() noexcept { return entry; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        rightPress = e.mods.isRightButtonDown();
        if (rightPress)
        {
            openEntry();
            return;
        }
        dragStartValue = value;
        dragStartY = e.position.y;
        attachment->beginGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (rightPress)
            return;
        const float dy = dragStartY - e.position.y;
        if (steps > 1)
            setReal (std::round (dragStartValue + dy / 16.0f));
        else
        {
            const float sens = e.mods.isCtrlDown() || e.mods.isShiftDown() ? 1000.0f : 180.0f;
            setNormalised (param->convertTo0to1 (dragStartValue) + dy / sens);
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (! rightPress)
            attachment->endGesture();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! rightPress)
            attachment->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float d = w.deltaY > 0 ? 1.0f : w.deltaY < 0 ? -1.0f : 0.0f;
        if (steps > 1)
            attachment->setValueAsCompleteGesture (clampSnap (std::round (value + d)));
        else
            attachment->setValueAsCompleteGesture (clampSnap (param->convertFrom0to1 (
                juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (value) + d * 0.02f))));
    }

private:
    void languageChanged() override { repaint(); }

    float clampSnap (float real) const
    {
        const auto range = param->getNormalisableRange();
        real = juce::jlimit (range.start, range.end, real);
        return snap ? juce::jlimit (range.start, range.end, snap (real)) : real;
    }
    void setReal (float real) { attachment->setValueAsPartOfGesture (clampSnap (real)); }
    void setNormalised (float n) { setReal (param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n))); }
    float normalised() const { return juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (value)); }

    juce::String valueText() const
    {
        auto s = param->getText (normalised(), 16);
        const auto unit = param->getLabel();
        return unit.isNotEmpty() ? s + " " + unit : s;
    }

    juce::RangedAudioParameter* param;
    juce::String key;
    juce::Colour accent;
    int steps;
    float value = 0.0f, dragStartValue = 0.0f, dragStartY = 0.0f;
    bool rightPress = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    ofx::gui::ValueEntry entry;
};

/** Boolean parameter as a lamp switch. */
class LampSwitch : public juce::Component, private ofx::gui::LanguageAware
{
public:
    LampSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& textKey,
                juce::Colour accentColour)
        : param (state.getParameter (paramId)), key (textKey), accent (accentColour)
    {
        attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { on = v > 0.5f; repaint(); });
        attachment->sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace th;
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (on ? panelRaised.brighter (0.1f) : panel.darker (0.2f));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (on ? accent.withAlpha (0.8f) : border);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        const float d = std::min (9.0f, b.getHeight() - 8.0f);
        const auto lamp = juce::Rectangle<float> (d, d).withCentre ({ b.getX() + 4.0f + d * 0.5f + 3.0f, b.getCentreY() });
        if (on)
        {
            g.setColour (accent.withAlpha (0.35f));
            g.fillEllipse (lamp.expanded (3.0f));
        }
        g.setColour (on ? accent : border.brighter (0.3f));
        g.fillEllipse (lamp);
        g.setColour (on ? text : textDim);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText (ofx::tr (key), b.withTrimmedLeft (d + 12.0f).toNearestInt(), juce::Justification::centredLeft, true);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()))
            attachment->setValueAsCompleteGesture (on ? 0.0f : 1.0f);
    }

private:
    void languageChanged() override { repaint(); }
    juce::RangedAudioParameter* param;
    juce::String key;
    juce::Colour accent;
    bool on = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Choice parameter as a row (or column) of buttons; item texts through "choice.<English item>". */
class Segmented : public juce::Component, private ofx::gui::LanguageAware
{
public:
    Segmented (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, juce::Colour accentColour,
               bool verticalLayout = false)
        : param (state.getParameter (paramId)), accent (accentColour), vertical (verticalLayout)
    {
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (param))
            items = cp->choices;
        attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { index = (int) std::lround (v); repaint(); });
        attachment->sendInitialUpdate();
    }

    int getIndex() const noexcept { return index; }

    void paint (juce::Graphics& g) override
    {
        using namespace th;
        const int n = items.size();
        if (n == 0)
            return;
        auto b = getLocalBounds().toFloat();
        g.setColour (panel.darker (0.25f));
        g.fillRoundedRectangle (b, 5.0f);
        for (int i = 0; i < n; ++i)
        {
            auto cell = cellBounds (i);
            const bool sel = i == index;
            if (sel)
            {
                g.setColour (accent.withAlpha (0.9f));
                g.fillRoundedRectangle (cell.reduced (2.0f), 4.0f);
            }
            g.setColour (sel ? background : textDim);
            g.setFont (juce::Font (11.0f, sel ? juce::Font::bold : juce::Font::plain));
            const auto key = "choice." + items[i];
            g.drawText (ofx::core::Translations::get().contains (key) ? ofx::tr (key) : items[i], cell.toNearestInt(),
                        juce::Justification::centred, true);
        }
        g.setColour (border);
        g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < items.size(); ++i)
            if (cellBounds (i).contains (e.position))
            {
                attachment->setValueAsCompleteGesture ((float) i);
                return;
            }
    }

private:
    juce::Rectangle<float> cellBounds (int i) const
    {
        const auto b = getLocalBounds().toFloat();
        const int n = juce::jmax (1, items.size());
        return vertical ? juce::Rectangle<float> (b.getX(), b.getY() + b.getHeight() * (float) i / (float) n, b.getWidth(), b.getHeight() / (float) n)
                        : juce::Rectangle<float> (b.getX() + b.getWidth() * (float) i / (float) n, b.getY(), b.getWidth() / (float) n, b.getHeight());
    }
    void languageChanged() override { repaint(); }

    juce::RangedAudioParameter* param;
    juce::Colour accent;
    bool vertical;
    juce::StringArray items;
    int index = 0;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Log-frequency response display driven by a callback (dB at a frequency). */
class CurveView : public juce::Component
{
public:
    std::function<double (double)> response;          ///< dB at hz
    std::function<double (double)> secondary;         ///< optional second curve (e.g. the other channel)
    juce::Colour accent = th::copper;
    double rangeDb = 18.0, minHz = 20.0, maxHz = 20000.0;
    std::vector<double> markers;                      ///< vertical marker lines (Hz)

    void paint (juce::Graphics& g) override
    {
        using namespace th;
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff101215));
        g.fillRoundedRectangle (b, 5.0f);
        auto r = b.reduced (6.0f, 6.0f);
        auto xOf = [&] (double hz) { return r.getX() + (float) (std::log (hz / minHz) / std::log (maxHz / minHz)) * r.getWidth(); };
        auto yOf = [&] (double db) { return r.getCentreY() - (float) (db / rangeDb) * r.getHeight() * 0.5f; };
        g.setFont (juce::Font (9.0f));
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            g.setColour (border.withAlpha (0.6f));
            g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
            g.setColour (textDim.withAlpha (0.7f));
            g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f),
                        juce::Rectangle<float> (30.0f, 10.0f).withCentre ({ xOf (f), r.getBottom() - 5.0f }).toNearestInt(),
                        juce::Justification::centred, false);
        }
        for (double d = -rangeDb; d <= rangeDb + 0.01; d += rangeDb / 3.0)
        {
            g.setColour (std::abs (d) < 0.01 ? textDim.withAlpha (0.8f) : border.withAlpha (0.6f));
            g.drawHorizontalLine ((int) yOf (d), r.getX(), r.getRight());
            g.setColour (textDim.withAlpha (0.7f));
            g.drawText (juce::String ((int) std::lround (d)), (int) r.getX() + 2, (int) yOf (d) - 11, 26, 10, juce::Justification::centredLeft, false);
        }
        for (double m : markers)
        {
            g.setColour (accent.withAlpha (0.35f));
            g.drawVerticalLine ((int) xOf (m), r.getY(), r.getBottom());
        }
        auto draw = [&] (const std::function<double (double)>& fn, juce::Colour colour, bool fill)
        {
            if (! fn || fn (minHz) < -500.0)
                return;
            juce::Path p;
            const int pts = std::max (32, (int) r.getWidth() / 2);
            for (int i = 0; i < pts; ++i)
            {
                const double hz = minHz * std::pow (maxHz / minHz, (double) i / (pts - 1));
                const float y = juce::jlimit (r.getY(), r.getBottom(), yOf (fn (hz)));
                if (i == 0) p.startNewSubPath (r.getX(), y); else p.lineTo (r.getX() + r.getWidth() * (float) i / (float) (pts - 1), y);
            }
            if (fill)
            {
                juce::Path f (p);
                f.lineTo (r.getRight(), r.getCentreY());
                f.lineTo (r.getX(), r.getCentreY());
                f.closeSubPath();
                g.setColour (colour.withAlpha (0.14f));
                g.fillPath (f);
            }
            g.setColour (colour);
            g.strokePath (p, juce::PathStrokeType (fill ? 2.0f : 1.4f));
        };
        draw (response, accent, true);
        draw (secondary, accent.withAlpha (0.55f).interpolatedWith (juce::Colours::white, 0.2f), false);
    }
};
} // namespace ofx::uikit
