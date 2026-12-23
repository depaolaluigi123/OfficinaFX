#include "SoundGeneratorEditor.h"

#include "SoundGeneratorIds.h"

#include <cmath>

namespace ofx::soundgenerator
{
namespace
{
    const juce::Colour kAccent { 0xffe0a84e };  // amber
    const juce::Colour kRunning { 0xffe5484d }; // power button when the generator runs

    constexpr int kKnobW = 72, kKnobH = 96;

    /** Deterministic pseudo random numbers in [-1, 1] for the pictures of the noises. */
    struct IconRandom
    {
        std::uint32_t s = 12345u;
        float next() noexcept
        {
            s = s * 1664525u + 1013904223u;
            return (float) ((s >> 8) & 0xffffu) / 32768.0f - 1.0f;
        }
    };
} // namespace

// ------------------------------------------------------------------------------------------ power button
PowerButton::PowerButton (juce::AudioProcessorValueTreeState& state, const juce::String& paramId) : param (state.getParameter (paramId))
{
    jassert (param != nullptr);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        on = v > 0.5f;
        repaint();
    });
    attachment->sendInitialUpdate();
}

void PowerButton::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto b = getLocalBounds().toFloat();
    const float d = juce::jmin (b.getWidth() - 6.0f, b.getHeight() - 24.0f);
    const auto c = juce::Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getY() + 3.0f + d * 0.5f });

    if (on)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (kRunning.withAlpha (0.10f * (float) (4 - i)));
            g.fillEllipse (c.expanded ((float) i * 3.0f));
        }
        g.setGradientFill (juce::ColourGradient (kRunning.brighter (0.3f), c.getX(), c.getY(), kRunning.darker (0.35f),
                                                 c.getRight(), c.getBottom(), false));
    }
    else
        g.setGradientFill (juce::ColourGradient (panelRaised.brighter (0.15f), c.getX(), c.getY(), panelRaised.darker (0.3f),
                                                 c.getRight(), c.getBottom(), false));
    g.fillEllipse (c);
    g.setColour (on ? kRunning.brighter (0.5f) : border.brighter (0.2f));
    g.drawEllipse (c.reduced (1.0f), 2.0f);

    // power symbol: an arc open at the top and a bar
    const auto centre = c.getCentre();
    const float r = d * 0.25f;
    juce::Path symbol;
    symbol.addCentredArc (centre.x, centre.y + 1.0f, r, r, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);
    symbol.startNewSubPath (centre.x, centre.y - r - 4.0f);
    symbol.lineTo (centre.x, centre.y - 1.0f);
    g.setColour (on ? juce::Colours::white : textDim);
    g.strokePath (symbol, juce::PathStrokeType (d * 0.065f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.setColour (on ? kRunning.brighter (0.2f) : textDim);
    g.drawText (tr (on ? "t.on" : "t.off"), getLocalBounds().removeFromBottom (18), juce::Justification::centred, false);
}

void PowerButton::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()))
        attachment->setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

// ------------------------------------------------------------------------------------------ note
NoteText::NoteText (const juce::String& k, juce::Colour c, bool warningIcon) : key (k), colour (c), icon (warningIcon)
{
    setInterceptsMouseClicks (false, false);
}

void NoteText::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    if (icon)
    {
        const auto t = b.removeFromTop (22).toFloat();
        const auto tri = juce::Rectangle<float> (22.0f, 20.0f).withCentre (t.getCentre());
        juce::Path p;
        p.addTriangle (tri.getCentreX(), tri.getY(), tri.getRight(), tri.getBottom(), tri.getX(), tri.getBottom());
        g.setColour (gui::theme::meterHigh);
        g.fillPath (p.createPathWithRoundedCorners (2.5f));
        g.setColour (gui::theme::background);
        g.fillRect (juce::Rectangle<float> (2.4f, 7.0f).withCentre ({ tri.getCentreX(), tri.getY() + 11.0f }));
        g.fillEllipse (juce::Rectangle<float> (2.8f, 2.8f).withCentre ({ tri.getCentreX(), tri.getBottom() - 4.0f }));
        b.removeFromTop (2);
    }
    g.setColour (colour);
    g.setFont (juce::Font (11.5f, icon ? juce::Font::bold : juce::Font::plain));
    g.drawFittedText (tr (key), b, icon ? juce::Justification::centredTop : juce::Justification::centred, 3, 0.9f);
}

// ------------------------------------------------------------------------------------------ wave selector
WaveSelector::WaveSelector (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, juce::Colour a)
    : param (state.getParameter (paramId)), accent (a)
{
    jassert (param != nullptr);
    if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (param))
        items = cp->choices;
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        index = (int) std::lround (v);
        repaint();
    });
    attachment->sendInitialUpdate();
}

juce::Rectangle<float> WaveSelector::cell (int i) const noexcept
{
    const auto b = getLocalBounds().toFloat();
    const float w = b.getWidth() / (float) kColumns, h = b.getHeight() / (float) kRows;
    return { b.getX() + w * (float) (i % kColumns), b.getY() + h * (float) (i / kColumns), w, h };
}

void WaveSelector::resized()
{
    buildIcons();
}

void WaveSelector::buildIcons()
{
    const auto c0 = cell (0);
    const float w = c0.getWidth() - 16.0f, h = 20.0f;
    const float mid = h * 0.5f, amp = h * 0.42f;
    constexpr int pts = 48;

    auto poly = [&] (auto fn)
    {
        juce::Path p;
        for (int i = 0; i <= pts; ++i)
        {
            const float u = (float) i / (float) pts;
            const float x = u * w, y = mid - amp * fn (u);
            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        return p;
    };
    auto fract = [] (float x) { return x - std::floor (x); };
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    icons[kSine] = poly ([&] (float u) { return std::sin (twoPi * 1.5f * u); });
    icons[kSquare] = poly ([&] (float u) { return fract (1.5f * u) < 0.5f ? 1.0f : -1.0f; });
    icons[kTriangle] = poly ([&] (float u) { return 4.0f * std::abs (fract (1.5f * u + 0.25f) - 0.5f) - 1.0f; });
    icons[kSaw] = poly ([&] (float u) { return 2.0f * fract (1.5f * u + 0.5f) - 1.0f; });
    icons[kSweep] = poly ([&] (float u) { return std::sin (twoPi * 1.2f * (std::exp (2.1f * u) - 1.0f)); });
    icons[kTwoTones] = poly ([&] (float u) { return 0.62f * std::sin (twoPi * 1.5f * u) + 0.38f * std::sin (twoPi * 6.0f * u); });

    // noises: white = independent values, pink = a mix of slow and fast, brown = slow random walk
    auto noisePath = [&] (int kind)
    {
        IconRandom rnd;
        std::array<float, pts + 1> v {};
        float walk = 0.0f, slow = 0.0f;
        for (int i = 0; i <= pts; ++i)
        {
            const float r = rnd.next();
            if (kind == 0)
                v[(size_t) i] = r;
            else if (kind == 1)
            {
                slow = 0.82f * slow + 0.18f * rnd.next() * 2.0f;
                v[(size_t) i] = 0.55f * slow + 0.45f * r;
            }
            else
            {
                walk = 0.9f * walk + 0.28f * r;
                v[(size_t) i] = walk * 1.6f;
            }
        }
        juce::Path p;
        for (int i = 0; i <= pts; ++i)
        {
            const float x = (float) i / (float) pts * w, y = mid - amp * juce::jlimit (-1.0f, 1.0f, v[(size_t) i]);
            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        return p;
    };
    icons[kWhiteNoise] = noisePath (0);
    icons[kPinkNoise] = noisePath (1);
    icons[kBrownNoise] = noisePath (2);

    juce::Path imp;
    imp.startNewSubPath (0.0f, mid);
    imp.lineTo (w, mid);
    for (float u : { 0.12f, 0.45f, 0.78f })
    {
        imp.startNewSubPath (u * w, mid);
        imp.lineTo (u * w, mid - amp);
    }
    icons[kImpulses] = imp;
}

void WaveSelector::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    for (int i = 0; i < (int) kNumSignals && i < items.size(); ++i)
    {
        const auto c = cell (i).reduced (2.0f);
        const bool sel = i == index;
        g.setColour (sel ? accent.withAlpha (0.18f) : panel.darker (0.25f));
        g.fillRoundedRectangle (c, 5.0f);
        g.setColour (sel ? accent : border);
        g.drawRoundedRectangle (c.reduced (0.5f), 5.0f, sel ? 1.6f : 1.0f);

        const auto iconArea = c.withHeight (26.0f).withTrimmedTop (5.0f);
        g.setColour (sel ? accent : textDim);
        g.saveState();
        g.addTransform (juce::AffineTransform::translation (iconArea.getCentreX() - (cell (0).getWidth() - 16.0f) * 0.5f,
                                                            iconArea.getCentreY() - 10.0f));
        g.strokePath (icons[(size_t) i], juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.restoreState();

        const auto key = "choice." + items[i];
        const auto name = core::Translations::get().contains (key) ? tr (key) : items[i];
        g.setColour (sel ? text : textDim);
        g.setFont (juce::Font (9.5f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (name, c.withTrimmedTop (28.0f).reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.85f);
    }
}

void WaveSelector::mouseUp (const juce::MouseEvent& e)
{
    for (int i = 0; i < (int) kNumSignals; ++i)
        if (cell (i).contains (e.position))
        {
            attachment->setValueAsCompleteGesture ((float) i);
            return;
        }
}

// ------------------------------------------------------------------------------------------ editor
SoundGeneratorEditor::SoundGeneratorEditor (SoundGeneratorProcessor& p)
    : OfxEditorBase (p, 620, 360),
      proc (p),
      header (p.getState(), p.getPresets(), "Sound Generator", kAccent),
      panelGen ("p.generator", kAccent),
      panelSignal ("p.signal", kAccent),
      panelOut ("p.output", kAccent),
      power (p.getState(), ids::on),
      warning ("t.warning", kAccent, true),
      noSettings ("t.noSettings", gui::theme::textDim, false),
      selector (p.getState(), ids::signal, kAccent),
      freqKnob (p.getState(), ids::frequency, "k.frequency", kAccent),
      freq1Knob (p.getState(), ids::frequency, "k.frequency1", kAccent),
      freq2Knob (p.getState(), ids::frequency2, "k.frequency2", kAccent),
      startKnob (p.getState(), ids::sweepStart, "k.sweepStart", kAccent),
      endKnob (p.getState(), ids::sweepEnd, "k.sweepEnd", kAccent),
      timeKnob (p.getState(), ids::sweepTime, "k.sweepTime", kAccent),
      rateKnob (p.getState(), ids::impulseRate, "k.impulseRate", kAccent),
      levelKnob (p.getState(), ids::level, "k.level", kAccent),
      loopToggle (p.getState(), ids::sweepLoop, "t.loop", kAccent),
      addInputToggle (p.getState(), ids::addInput, "t.addInput", kAccent),
      channelsChoice (p.getState(), ids::channels, "k.channels"),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 620, 40);
    place (panelGen, 8, 48, 112, 304);
    place (panelSignal, 128, 48, 296, 304);
    place (panelOut, 432, 48, 180, 304);

    place (power, 16, 78, 96, 114);
    place (warning, 14, 214, 100, 78);

    place (selector, 136, 76, 280, 104);
    place (noSettings, 136, 196, 280, 60);
    place (loopToggle, 150, 298, 120, 24);

    place (levelKnob, 440, 76, 90, kKnobH);
    place (channelsChoice, 440, 188, 90, 38);
    place (meterIn, 538, 76, 34, 226);
    place (meterOut, 574, 76, 34, 226);
    place (addInputToggle, 440, 318, 160, 24);

    for (auto* k : { &freqKnob, &freq1Knob, &freq2Knob, &startKnob, &endKnob, &timeKnob, &rateKnob })
        content.addChildComponent (*k);

    signalWatch = std::make_unique<juce::ParameterAttachment> (*p.getState().getParameter (ids::signal),
                                                               [this] (float v) { showControlsFor ((int) std::lround (v)); });
    signalWatch->sendInitialUpdate();

    finishSetup();
    startTimerHz (30);
}

SoundGeneratorEditor::~SoundGeneratorEditor()
{
    stopTimer();
}

void SoundGeneratorEditor::showControlsFor (int signal)
{
    std::vector<juce::Component*> shown;
    switch (signal)
    {
        case kSine:
        case kSquare:
        case kTriangle:
        case kSaw: shown = { &freqKnob }; break;
        case kTwoTones: shown = { &freq1Knob, &freq2Knob }; break;
        case kSweep: shown = { &startKnob, &endKnob, &timeKnob }; break;
        case kImpulses: shown = { &rateKnob }; break;
        default: break;
    }
    for (auto* k : { (juce::Component*) &freqKnob, (juce::Component*) &freq1Knob, (juce::Component*) &freq2Knob,
                     (juce::Component*) &startKnob, (juce::Component*) &endKnob, (juce::Component*) &timeKnob,
                     (juce::Component*) &rateKnob })
        k->setVisible (std::find (shown.begin(), shown.end(), k) != shown.end());

    constexpr int slot = 92, areaX = 136, areaW = 280;
    const int n = (int) shown.size();
    const int x0 = areaX + (areaW - n * slot) / 2 + (slot - kKnobW) / 2;
    for (int i = 0; i < n; ++i)
        shown[(size_t) i]->setBounds (x0 + i * slot, 192, kKnobW, kKnobH);

    noSettings.setVisible (n == 0);
    loopToggle.setVisible (signal == kSweep);
}

void SoundGeneratorEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::soundgenerator
