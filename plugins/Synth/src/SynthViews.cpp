#include "SynthViews.h"

#include <cmath>

namespace ofx::synth
{
namespace theme = gui::theme;

// ------------------------------------------------------------------------------------------ knob
MiniKnob::MiniKnob (SynthProcessor& p, int index, const juce::String& key, juce::Colour accent)
    : param (p.getState().getParameter (paramId (index))), labelKey (key)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setVelocityModeParameters (1.0, 1, 0.0, false, juce::ModifierKeys::ctrlModifier);
    slider.setMouseDragSensitivity (180);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.getState(), param->getParameterID(), slider);
    auto* parameter = param;
    slider.textFromValueFunction = [parameter] (double v) { return parameter->getText (parameter->convertTo0to1 ((float) v), 16); };
    slider.valueFromTextFunction = [parameter] (const juce::String& t)
    {
        return (double) parameter->convertFrom0to1 (parameter->getValueForText (t));
    };
    slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    slider.onDragStart = [this] { dragging = true, repaint(); };
    slider.onDragEnd = [this] { dragging = false, repaint(); };
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);
}

void MiniKnob::resized() { slider.setBounds (getLocalBounds().withTrimmedBottom (13)); }

juce::String MiniKnob::valueText() const { return param->getText (param->getValue(), 16); }

juce::String MiniKnob::shownText() const
{
    auto& s = const_cast<gui::ValueSlider&> (slider);
    return hovered || dragging || s.getEntry().isOpen() ? valueText() : nameText();
}

void MiniKnob::paint (juce::Graphics& g)
{
    const auto text = shownText();
    g.setColour (text != nameText() ? theme::text : theme::textDim);
    g.setFont (juce::Font (10.0f));
    g.drawFittedText (text, getLocalBounds().removeFromBottom (13), juce::Justification::centred, 1, 0.75f);
}

// ------------------------------------------------------------------------------------------ section
Section::Section (SynthProcessor& p, juce::String key, juce::Colour a, int onParam) : titleKey (std::move (key)), accent (a)
{
    if (onParam >= 0)
    {
        power = std::make_unique<juce::ToggleButton>();
        power->setColour (juce::ToggleButton::tickColourId, accent);
        power->onStateChange = [this] { refresh (power->getToggleState()); };
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.getState(), paramId (onParam), *power);
        addAndMakeVisible (*power);
        power->setBounds (4, 3, 34, 18);
        isOn = power->getToggleState();
    }
}

Section::~Section() = default;

void Section::add (juce::Component& c, int x, int y, int w, int h)
{
    addAndMakeVisible (c);
    c.setBounds (x, y, w, h);
    body.push_back (&c);
    c.setAlpha (isOn ? 1.0f : 0.45f);
}

void Section::refresh (bool on)
{
    if (on == isOn)
        return;
    isOn = on;
    for (auto* c : body)
        c->setAlpha (on ? 1.0f : 0.45f);
    repaint();
}

void Section::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (theme::panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (dragging ? accent : theme::border);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    if (titleKey.isEmpty())
        return;
    const int x = power != nullptr ? 42 : 18;
    if (power == nullptr)
    {
        g.setColour (accent);
        g.fillRoundedRectangle (10.0f, 7.0f, 3.0f, 10.0f, 1.5f);
    }
    g.setColour (isOn ? theme::text : theme::textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const auto key = core::Translations::get().contains (titleKey) ? tr (titleKey) : titleKey;
    g.drawFittedText (key.toUpperCase(), x, 4, getWidth() - x - 6, 16, juce::Justification::centredLeft, 1, 0.8f);
}

void Section::mouseDrag (const juce::MouseEvent& e)
{
    if (onDrop && e.getMouseDownY() < kTitle && e.getDistanceFromDragStart() > 5 && ! dragging)
    {
        dragging = true;
        repaint();
    }
}

void Section::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    dragging = false;
    repaint();
    onDrop (e.getEventRelativeTo (getParentComponent()).getPosition());
}

// ------------------------------------------------------------------------------------------ drawings
void Display::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (theme::background);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (theme::border);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    const auto inner = r.reduced (3.0f);
    const float zero = unipolar() ? inner.getBottom() : inner.getCentreY();
    const float amp = unipolar() ? inner.getHeight() : 0.5f * inner.getHeight();
    g.drawHorizontalLine ((int) inner.getCentreY(), inner.getX(), inner.getRight());

    juce::Path p;
    const int points = juce::jmax (2, (int) inner.getWidth());
    for (int i = 0; i <= points; ++i)
    {
        const double x = (double) i / points;
        const float y = juce::jlimit (inner.getY(), inner.getBottom(), zero - amp * (float) curve (x));
        if (i == 0)
            p.startNewSubPath (inner.getX(), y);
        else
            p.lineTo (inner.getX() + (float) x * inner.getWidth(), y);
    }
    g.setColour (accent);
    g.strokePath (p, juce::PathStrokeType (1.4f));
}

namespace
{
    class WaveDisplay : public Display
    {
    public:
        WaveDisplay (SynthProcessor& p, juce::Colour a, int n) : Display (p, a), o (n) {}
        double stamp() const override { return proc.value (osc (o, oWave)) * 10.0 + proc.value (osc (o, oShape)); }
        double curve (double x) const override
        {
            const auto& tables = Tables::get();
            const int wave = (int) proc.value (osc (o, oWave));
            const double h = proc.value (osc (o, oShape)), p = x * 2.0 - std::floor (x * 2.0);
            if (wave == wBell)
                return 0.9 * tables.sine (p + (0.8 + 3.2 * h) / kTwoPi * tables.sine (3.5 * x * 2.0));
            if (wave == wNoise)
            {
                std::uint32_t s = 1u + (std::uint32_t) (x * 500.0) * 2654435761u;
                xorshift (s);
                return 0.8 * (h * tables.sine (6.0 * x) + (1.0 - 0.6 * h) * randomBipolar (s) * 0.6);
            }
            if (wave == wSuperSaw)
            {
                static constexpr double spread[3] = { -0.62, 0.19, 0.97 };
                double y = 2.0 * p - 1.0;
                for (double k : spread)
                {
                    const double q = x * 2.0 * (1.0 + (0.01 + 0.05 * h) * k) + 0.37 * k;
                    y += (0.35 + 0.55 * h) * (2.0 * (q - std::floor (q)) - 1.0);
                }
                return 0.45 * y;
            }
            const auto shape = detail::shapeFor (wave, h, 1.0 / 400.0);
            return 0.9 * shape (p);
        }

    private:
        int o;
    };

    class FilterDisplay : public Display
    {
    public:
        FilterDisplay (SynthProcessor& p, juce::Colour a, int n) : Display (p, a), f (n) {}
        bool unipolar() const override { return true; }
        double stamp() const override
        {
            return proc.value (filter (f, fType)) * 100000.0 + proc.value (filter (f, fCutoff)) + proc.value (filter (f, fReso)) * 7.0e7;
        }
        /** 20 Hz..20 kHz across, -48..+24 dB up: the analogue shape of each type. */
        double curve (double x) const override
        {
            const double hz = 20.0 * std::pow (1000.0, x), fc = proc.value (filter (f, fCutoff)), reso = proc.value (filter (f, fReso));
            const int type = (int) proc.value (filter (f, fType));
            const double w = hz / fc, q = 0.707 * std::pow (28.0, reso);
            const auto den = [w] (double qq) { return std::sqrt ((1.0 - w * w) * (1.0 - w * w) + (w / qq) * (w / qq)); };
            double m = 1.0;
            switch (type)
            {
                case ftLp12: m = 1.0 / den (q); break;
                case ftLp24: m = 1.0 / (den (q) * den (0.707)); break;
                case ftHp12: m = w * w / den (q); break;
                case ftHp24: m = w * w * w * w / (den (q) * den (0.707)); break;
                case ftBandPass: m = (w / q) / den (q); break;
                case ftNotch: m = std::abs (1.0 - w * w) / den (q); break;
                case ftComb:
                {
                    const double g = 0.3 + 0.67 * reso;
                    m = (1.0 - 0.6 * g) / std::sqrt (1.0 + g * g - 2.0 * g * std::cos (kTwoPi * w));
                    break;
                }
                case ftFormant:
                {
                    static constexpr double formant[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 290, 2250, 3000 },
                                                              { 570, 840, 2410 }, { 300, 870, 2240 } };
                    static constexpr double weight[3] = { 1.6, 1.0, 0.6 };
                    const double at = 4.0 * juce::jlimit (0.0, 1.0, std::log (fc / 100.0) / std::log (100.0));
                    const int v = std::min (3, (int) at);
                    m = 0.0;
                    for (int b = 0; b < 3; ++b)
                    {
                        const double c = formant[v][b] + (at - v) * (formant[v + 1][b] - formant[v][b]);
                        const double r = hz / c, bq = 4.0 + 16.0 * reso;
                        m += weight[b] * (r / bq) / std::sqrt ((1.0 - r * r) * (1.0 - r * r) + (r / bq) * (r / bq));
                    }
                    break;
                }
                default:
                {
                    const double k = 4.2 * reso;
                    const double re = 1.0 - 6.0 * w * w + w * w * w * w + k, im = 4.0 * w - 4.0 * w * w * w;
                    m = (1.0 + 0.4 * k) / std::sqrt (re * re + im * im + 1.0e-9);
                    break;
                }
            }
            if (type <= ftNotch)
                m /= std::sqrt (std::max (1.0, q / 1.4));
            return (20.0 * std::log10 (m + 1.0e-6) + 48.0) / 72.0;
        }

    private:
        int f;
    };

    class EnvDisplay : public Display
    {
    public:
        EnvDisplay (SynthProcessor& p, juce::Colour a, int n) : Display (p, a), e (n) {}
        bool unipolar() const override { return true; }
        double stamp() const override
        {
            double h = 0.0;
            for (int i = 0; i < kEnvParams; ++i)
                h = h * 1.37 + proc.value (env (e, i));
            return h;
        }
        double curve (double x) const override
        {
            const auto v = [this] (int i) { return (double) proc.value (env (e, i)); };
            // times on a square root scale, so that short ones are seen next to long ones
            const auto width = [] (double ms) { return std::sqrt (ms); };
            const double d = width (v (eDelay)), a = width (v (eAttack)) + 2.0, h = width (v (eHold)), dc = width (v (eDecay)) + 2.0,
                         r = width (v (eRelease)) + 2.0;
            const double sustainWidth = 0.25 * (d + a + h + dc + r);
            const double t = x * (d + a + h + dc + sustainWidth + r), s = v (eSustain), c = v (eCurve);
            const auto bend = [] (double u, double k) { return u * (1.0 + k) / (1.0 + k * u); };
            const double up = std::expm1 (2.0 * c), down = std::expm1 (4.0 * c);
            if (t < d)
                return 0.0;
            if (t < d + a)
                return bend ((t - d) / a, up);
            if (t < d + a + h)
                return 1.0;
            if (t < d + a + h + dc)
                return 1.0 + (s - 1.0) * bend ((t - d - a - h) / dc, down);
            if (t < d + a + h + dc + sustainWidth)
                return s;
            return s * (1.0 - bend (std::min (1.0, (t - d - a - h - dc - sustainWidth) / r), down));
        }

    private:
        int e;
    };

    class LfoDisplay : public Display
    {
    public:
        LfoDisplay (SynthProcessor& p, juce::Colour a, int n) : Display (p, a), l (n) {}
        double stamp() const override { return proc.value (lfo (l, lWave)); }
        double curve (double x) const override
        {
            LfoState s;
            s.start (99u + (std::uint32_t) l);
            const double cycles = 2.5 * x;
            for (int i = 0; i < (int) cycles; ++i)
                s.advance (1.0, 1, false);
            s.phase = cycles - std::floor (cycles);
            return 0.9 * s.value (static_cast<LfoWave> ((int) proc.value (lfo (l, lWave))));
        }

    private:
        int l;
    };
} // namespace

std::unique_ptr<Display> makeWaveDisplay (SynthProcessor& p, juce::Colour a, int n) { return std::make_unique<WaveDisplay> (p, a, n); }
std::unique_ptr<Display> makeFilterDisplay (SynthProcessor& p, juce::Colour a, int n) { return std::make_unique<FilterDisplay> (p, a, n); }
std::unique_ptr<Display> makeEnvDisplay (SynthProcessor& p, juce::Colour a, int n) { return std::make_unique<EnvDisplay> (p, a, n); }
std::unique_ptr<Display> makeLfoDisplay (SynthProcessor& p, juce::Colour a, int n) { return std::make_unique<LfoDisplay> (p, a, n); }

// ------------------------------------------------------------------------------------------ keyboard
namespace
{
    bool isBlack (int note)
    {
        const int n = note % 12;
        return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
    }
    int whitesBefore (int note)
    {
        int count = 0;
        for (int n = Keyboard::kFirst; n < note; ++n)
            count += isBlack (n) ? 0 : 1;
        return count;
    }
}

juce::Rectangle<float> Keyboard::keyBounds (int note) const
{
    const float white = (float) getWidth() / (float) whitesBefore (kLast + 1);
    const float x = white * (float) whitesBefore (note);
    if (isBlack (note))
        return { x - 0.3f * white, 0.0f, 0.6f * white, 0.62f * (float) getHeight() };
    return { x, 0.0f, white, (float) getHeight() };
}

int Keyboard::noteAt (juce::Point<float> p) const
{
    for (int n = kFirst; n <= kLast; ++n)
        if (isBlack (n) && keyBounds (n).contains (p))
            return n;
    for (int n = kFirst; n <= kLast; ++n)
        if (! isBlack (n) && keyBounds (n).contains (p))
            return n;
    return -1;
}

void Keyboard::paint (juce::Graphics& g)
{
    const juce::Colour accent = theme::copper;
    for (int pass = 0; pass < 2; ++pass)
        for (int n = kFirst; n <= kLast; ++n)
        {
            if (isBlack (n) != (pass == 1))
                continue;
            const auto r = keyBounds (n).reduced (0.5f, 0.0f);
            g.setColour (lit[(size_t) n] || n == held ? accent : pass == 1 ? theme::background : juce::Colour (0xffc9ccd1));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (theme::border);
            g.drawRoundedRectangle (r, 2.0f, 1.0f);
            if (n % 12 == 0)
            {
                g.setColour (theme::panel);
                g.setFont (juce::Font (9.0f));
                g.drawText ("C" + juce::String (n / 12 - 1), r.toNearestInt().removeFromBottom (12), juce::Justification::centred, false);
            }
        }
}

void Keyboard::press (const juce::MouseEvent& e)
{
    const int note = noteAt (e.position);
    if (note == held)
        return;
    release();
    if (note >= 0)
    {
        held = note;
        // lower on the key is louder
        proc.keyFromEditor (note, juce::jlimit (0.15f, 1.0f, 0.3f + 0.8f * e.position.y / (float) getHeight()));
        repaint();
    }
}

void Keyboard::release()
{
    if (held >= 0)
    {
        proc.keyFromEditor (held, 0.0f);
        held = -1;
        repaint();
    }
}

void Keyboard::refresh()
{
    bool changed = false;
    for (int n = kFirst; n <= kLast; ++n)
    {
        const bool on = proc.isSounding (n);
        changed = changed || on != lit[(size_t) n];
        lit[(size_t) n] = on;
    }
    if (changed)
        repaint();
}

// ------------------------------------------------------------------------------------------ arp step
ArpStep::ArpStep (SynthProcessor& p, int s, juce::Colour a)
    : proc (p), step (s), accent (a), state (p.getState().getParameter (paramId (pArpStep + s))),
      velocity (p.getState().getParameter (paramId (pArpVel + s)))
{
}

void ArpStep::paint (juce::Graphics& g)
{
    const int what = (int) std::lround (state->convertFrom0to1 (state->getValue()));
    const bool used = step < (int) proc.value (pArpLength);
    g.setOpacity (1.0f);
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    auto top = r.removeFromTop (34.0f);
    g.setColour (what == stepNote ? accent.withAlpha (used ? 0.5f : 0.2f) : what == stepTie ? accent.withAlpha (used ? 0.22f : 0.1f) : theme::panelRaised);
    g.fillRoundedRectangle (top, 4.0f);
    g.setColour (theme::border);
    g.drawRoundedRectangle (top, 4.0f, 1.0f);
    g.setColour (used ? theme::text : theme::textDim);
    g.setFont (juce::Font (11.0f));
    g.drawFittedText (tr (what == stepNote ? "s.note" : what == stepTie ? "s.tie" : "s.rest"), top.toNearestInt(), juce::Justification::centred, 1, 0.8f);

    auto number = r.removeFromBottom (14.0f);
    r.reduce (10.0f, 4.0f);
    g.setColour (theme::background);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (accent.withAlpha (used && what == stepNote ? 1.0f : 0.3f));
    g.fillRoundedRectangle (r.withTrimmedTop (r.getHeight() * (1.0f - velocity->getValue())), 3.0f);
    g.setColour (theme::textDim);
    g.drawText (juce::String (step + 1), number.toNearestInt(), juce::Justification::centred, false);
}

void ArpStep::setVelocity (float y)
{
    const float top = 40.0f, bottom = (float) getHeight() - 20.0f;
    velocity->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (bottom - y) / (bottom - top)));
    repaint();
}

void ArpStep::mouseDown (const juce::MouseEvent& e)
{
    if (e.y < 36)
    {
        const int what = (int) std::lround (state->convertFrom0to1 (state->getValue()));
        const int next = what == stepNote ? stepTie : what == stepTie ? stepRest : stepNote;
        state->beginChangeGesture();
        state->setValueNotifyingHost (state->convertTo0to1 ((float) next));
        state->endChangeGesture();
        repaint();
        return;
    }
    editing = true;
    velocity->beginChangeGesture();
    setVelocity (e.position.y);
}

void ArpStep::mouseDrag (const juce::MouseEvent& e)
{
    if (editing)
        setVelocity (e.position.y);
}

void ArpStep::mouseUp (const juce::MouseEvent&)
{
    if (editing)
        velocity->endChangeGesture();
    editing = false;
}

void ArpStep::refresh()
{
    const int length = (int) proc.value (pArpLength);
    if (state->getValue() != shownState || velocity->getValue() != shownVelocity || length != shownLength)
    {
        shownState = state->getValue();
        shownVelocity = velocity->getValue();
        shownLength = length;
        repaint();
    }
}
} // namespace ofx::synth
