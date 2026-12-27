#include "SynthEditor.h"

namespace ofx::synth
{
namespace theme = gui::theme;

namespace
{
    const juce::Colour kOsc { 0xff6fb7c9 }, kFilterColour { 0xffd9844a }, kEnvColour { 0xff7fb38a }, kModColour { 0xffb08fd6 },
        kFxColour { 0xffd9b44a }, kMain { 0xffd9844a };
    constexpr int kKnobH = 50;

    class Caption : public juce::Component, private gui::LanguageAware
    {
    public:
        explicit Caption (juce::String k) : key (std::move (k)) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (theme::textDim);
            g.setFont (juce::Font (11.0f));
            g.drawFittedText (tr (key), getLocalBounds(), juce::Justification::centredLeft, 1, 0.8f);
        }

    private:
        void languageChanged() override { repaint(); }
        juce::String key;
    };

    /** A horizontal slider for the amounts of the matrix, from -100 % to +100 %. */
    class AmountSlider : public juce::Component
    {
    public:
        AmountSlider (SynthProcessor& p, int index)
        {
            slider.setSliderStyle (juce::Slider::LinearBar);
            slider.setColour (juce::Slider::trackColourId, kModColour.withAlpha (0.45f));
            slider.setColour (juce::Slider::backgroundColourId, theme::background);
            slider.setColour (juce::Slider::textBoxTextColourId, theme::text);
            slider.setColour (juce::Slider::textBoxOutlineColourId, theme::border);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.getState(), paramId (index), slider);
            slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (100.0 * v)) + " %"; };
            slider.valueFromTextFunction = [] (const juce::String& t) { return 0.01 * t.getDoubleValue(); };
            slider.setDoubleClickReturnValue (true, 0.0);
            slider.updateText();
            addAndMakeVisible (slider);
        }
        void resized() override { slider.setBounds (getLocalBounds()); }

    private:
        gui::ValueSlider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
} // namespace

void SynthEditor::InnerLook::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float pos, float minPos,
                                              float maxPos, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearBar)
    {
        gui::OfxLookAndFeel::drawLinearSlider (g, x, y, width, height, pos, minPos, maxPos, style, slider);
        return;
    }
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    g.setColour (theme::background);
    g.fillRect (r);
    const float middle = r.getCentreX();
    g.setColour (slider.findColour (juce::Slider::trackColourId));
    g.fillRect (r.withX (juce::jmin (middle, pos)).withWidth (std::abs (pos - middle)));
    g.setColour (theme::border);
    // the middle is marked above and below the figures, not through them
    g.fillRect (middle - 0.5f, r.getY(), 1.0f, 4.0f);
    g.fillRect (middle - 0.5f, r.getBottom() - 4.0f, 1.0f, 4.0f);
}

// ------------------------------------------------------------------------------------------ helpers
Section& SynthEditor::section (juce::Component& parent, const juce::String& key, juce::Rectangle<int> bounds, int onParam)
{
    auto& s = keep (std::make_unique<Section> (proc, key, kMain, onParam));
    parent.addAndMakeVisible (s);
    s.setComponentID (key);
    s.setBounds (bounds);
    return s;
}

void SynthEditor::knob (Section& s, int index, const juce::String& key, int x, int y, int w)
{
    const bool modulation = (index >= pLfo && index < pMacro + kMacroCount);
    const bool isOsc = index >= pSync && index < pFilter;
    const bool isEnv = index >= pEnv && index < pLfo;
    const bool isFx = index >= pDriveOn;
    const auto colour = modulation && ! isEnv ? kModColour : isEnv ? kEnvColour : isOsc ? kOsc : isFx ? kFxColour : kMain;
    s.add (keep (std::make_unique<MiniKnob> (proc, index, key, colour)), x, y, w, kKnobH);
}

void SynthEditor::choice (Section& s, int index, const juce::String& key, int x, int y, int w)
{
    s.add (keep (std::make_unique<gui::OfxChoice> (proc.getState(), paramId (index), key)), x, y, w, key.isEmpty() ? 22 : 34);
}

void SynthEditor::toggle (Section& s, int index, const juce::String& key, int x, int y, int w)
{
    s.add (keep (std::make_unique<gui::OfxToggle> (proc.getState(), paramId (index), key, kMain)), x, y, w, 20);
}

void SynthEditor::display (Section& s, std::unique_ptr<Display> d, int x, int y, int w, int h)
{
    auto& ref = keep (std::move (d));
    displays.push_back (&ref);
    s.add (ref, x, y, w, h);
}

// ------------------------------------------------------------------------------------------ editor
SynthEditor::SynthEditor (SynthProcessor& p)
    : OfxEditorBase (p, kWidth, kHeight),
      proc (p),
      header (p.getState(), p.getPresets(), "Synth", kMain),
      tabs ({ "tab.lfo", "tab.matrix", "tab.fx", "tab.arp", "tab.voice" }, kMain),
      envTabs ({ "tab.env1", "tab.env2", "tab.env3" }, kEnvColour),
      keyboard (p)
{
    look.inside = this;
    content.setLookAndFeel (&look);
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, kWidth, 40);

    // ---------------- oscillators
    for (int n = 0; n < kOscCount; ++n)
    {
        auto& s = section (content, "p.osc" + juce::String (n + 1), { 6 + n * 304, 46, 300, 216 }, osc (n, oOn));
        choice (s, osc (n, oWave), "c.wave", 8, 22, 150);
        choice (s, osc (n, oRoute), "c.route", 164, 22, 128);
        display (s, makeWaveDisplay (proc, kOsc, n), 8, 60, 284, 44);
        static const char* keys[] = { "k.shape", "k.octave", "k.semi", "k.fine", "k.level", "k.pan" };
        static constexpr int fields[] = { oShape, oOctave, oSemi, oFine, oLevel, oPan };
        for (int k = 0; k < 6; ++k)
            knob (s, osc (n, fields[k]), keys[k], 6 + k * 48, 108);
        knob (s, osc (n, oPhase), "k.phase", 6, 160);
        toggle (s, osc (n, oRetrig), "t.retrig", 66, 174, 108);
        toggle (s, osc (n, oKeytrack), "t.keytrack", 180, 174, 114);
    }
    {
        auto& s = section (content, "p.sources", { 918, 46, 316, 216 });
        // sub
        toggle (s, pSubOn, "t.sub", 8, 24, 96);
        choice (s, pSubRoute, "", 8, 48, 96);
        choice (s, pSubWave, "c.wave", 108, 24, 84);
        choice (s, pSubOctave, "c.octave", 196, 24, 68);
        knob (s, pSubLevel, "k.level", 266, 22, 46);
        // noise
        toggle (s, pNoiseOn, "t.noise", 8, 86, 96);
        choice (s, pNoiseRoute, "", 8, 110, 96);
        choice (s, pNoiseType, "c.type", 108, 86, 98);
        knob (s, pNoiseColour, "k.colour", 214, 84);
        knob (s, pNoiseLevel, "k.level", 264, 84);
        // string
        toggle (s, pStringOn, "t.string", 6, 148, 78);
        choice (s, pStringRoute, "", 6, 172, 78);
        static const char* keys[] = { "k.octave", "k.decay", "k.bright", "k.position", "k.level" };
        static constexpr int params[] = { pStringOctave, pStringDecay, pStringBright, pStringPos, pStringLevel };
        for (int k = 0; k < 5; ++k)
            knob (s, params[k], keys[k], 85 + k * 45, 152, 45);
    }

    // ---------------- cross modulation, filters, envelopes, master
    {
        auto& s = section (content, "p.cross", { 6, 266, 128, 170 });
        choice (s, pRouting, "c.routing", 6, 24, 116);
        toggle (s, pSync, "t.hardsync", 8, 68, 116);
        knob (s, pFm21, "k.fm21", 4, 100, 40);
        knob (s, pFm31, "k.fm31", 44, 100, 40);
        knob (s, pRing, "k.ring", 84, 100, 40);
    }
    for (int n = 0; n < kFilterCount; ++n)
    {
        auto& s = section (content, "p.filter" + juce::String (n + 1), { 138 + n * 268, 266, 264, 170 }, filter (n, fOn));
        choice (s, filter (n, fType), "c.type", 8, 22, 150);
        display (s, makeFilterDisplay (proc, kFilterColour, n), 8, 60, 248, 50);
        static const char* keys[] = { "k.cutoff", "k.reso", "k.drive", "k.keytrack", "k.envamt" };
        static constexpr int fields[] = { fCutoff, fReso, fDrive, fKey, fEnv };
        for (int k = 0; k < 5; ++k)
            knob (s, filter (n, fields[k]), keys[k], 7 + k * 50, 114, 50);
    }
    {
        auto& s = section (content, "p.env", { 674, 266, 334, 170 });
        s.add (envTabs, 8, 22, 318, 20);
        for (int n = 0; n < kEnvCount; ++n)
        {
            auto& page = keep (std::make_unique<Section> (proc, juce::String(), kEnvColour));
            envPages[(size_t) n] = &page;
            s.add (page, 1, 44, 332, 124);
            auto& e = static_cast<Section&> (page);
            display (e, makeEnvDisplay (proc, kEnvColour, n), 7, 2, 318, 62);
            static const char* keys[] = { "k.delay", "k.attack", "k.hold", "k.decay", "k.sustain", "k.release", "k.curve" };
            for (int k = 0; k < kEnvParams; ++k)
                knob (e, env (n, k), keys[k], 5 + k * 46, 68, 46);
        }
        envTabs.onChange = [this] (int i) { showEnvelope (i); };
        showEnvelope (0);
    }
    {
        auto& s = section (content, "p.master", { 1012, 266, 222, 170 });
        choice (s, pMode, "c.mode", 8, 22, 120);
        knob (s, pVolume, "k.volume", 4, 60);
        knob (s, pVoices, "k.voices", 56, 60);
        knob (s, pGlide, "k.glide", 108, 60);
        knob (s, pUnison, "k.unison", 4, 114);
        knob (s, pDetune, "k.detune", 56, 114);
        knob (s, pUniWidth, "k.width", 108, 114);
        meter = std::make_unique<gui::OfxMeter> (gui::OfxMeter::Kind::Level, 2, "m.out");
        s.add (*meter, 172, 22, 40, 142);
    }

    // ---------------- tabs
    content.addAndMakeVisible (tabs);
    tabs.setBounds (6, 440, 640, 24);
    auto& hint = keep (std::make_unique<Caption> ("h.drag"));
    content.addChildComponent (hint);
    hint.setBounds (660, 440, 574, 24);
    for (auto& page : pages)
    {
        content.addChildComponent (page);
        page.setBounds (6, 466, 1228, 256);
    }
    tabs.onChange = [this, &hint] (int page)
    {
        for (int i = 0; i < kNumPages; ++i)
            pages[(size_t) i].setVisible (i == page);
        hint.setVisible (page == pageFx);
    };

    // LFOs
    for (int n = 0; n < kLfoCount; ++n)
    {
        auto& s = section (pages[pageLfo], "LFO " + juce::String (n + 1), { n * 308, 0, 304, 256 });
        choice (s, lfo (n, lWave), "c.wave", 8, 24, 180);
        display (s, makeLfoDisplay (proc, kModColour, n), 8, 64, 288, 66);
        toggle (s, lfo (n, lSync), "t.sync", 10, 138, 80);
        toggle (s, lfo (n, lOneShot), "t.oneshot", 94, 138, 100);
        toggle (s, lfo (n, lPerVoice), "t.pervoice", 198, 138, 100);
        choice (s, lfo (n, lDiv), "c.division", 8, 166, 140);
        choice (s, lfo (n, lMod), "c.modifier", 156, 166, 140);
        knob (s, lfo (n, lRate), "k.rate", 70, 202, 70);
        knob (s, lfo (n, lFade), "k.fade", 164, 202, 70);
    }

    // matrix
    {
        auto& s = section (pages[pageMatrix], "", { 0, 0, 1228, 256 });
        for (int column = 0; column < 2; ++column)
        {
            const int x = 8 + column * 510;
            s.add (keep (std::make_unique<Caption> ("h.source")), x + 2, 6, 110, 16);
            s.add (keep (std::make_unique<Caption> ("h.amount")), x + 118, 6, 100, 16);
            s.add (keep (std::make_unique<Caption> ("h.dest")), x + 236, 6, 140, 16);
            s.add (keep (std::make_unique<Caption> ("h.via")), x + 388, 6, 100, 16);
        }
        for (int n = 0; n < kMatrixSlots; ++n)
        {
            const int x = 8 + (n / 6) * 510, y = 28 + (n % 6) * 37;
            choice (s, matrix (n, mSource), "", x, y, 112);
            s.add (keep (std::make_unique<AmountSlider> (proc, matrix (n, mAmount))), x + 118, y, 112, 22);
            choice (s, matrix (n, mDest), "", x + 236, y, 148);
            choice (s, matrix (n, mVia), "", x + 390, y, 108);
        }
        for (int m = 0; m < kMacroCount; ++m)
            knob (s, pMacro + m, "k.macro" + juce::String (m + 1), 1042 + (m % 2) * 90, 50 + (m / 2) * 80, 80);
    }

    // effects
    {
        static const char* titles[kNumFx] = { "choice.Drive", "choice.EQ", "choice.Chorus", "choice.Phaser", "choice.Flanger",
                                              "choice.Tremolo", "choice.Rotary", "choice.Delay", "choice.Reverb",
                                              "choice.Compressor", "choice.Width" };
        static constexpr int onParams[kNumFx] = { pDriveOn, pEqOn, pChorusOn, pPhaserOn, pFlangerOn, pTremOn, pRotaryOn,
                                                  pDelayOn, pReverbOn, pCompOn, pWidthOn };
        for (int fx = 0; fx < kNumFx; ++fx)
        {
            auto& s = section (pages[pageFx], titles[fx], { 0, 0, 202, 126 }, onParams[fx]);
            fxSections[(size_t) fx] = &s;
            const auto knobs = [this, &s] (std::initializer_list<std::pair<int, const char*>> list, int x, int y)
            {
                for (const auto& [index, key] : list)
                {
                    knob (s, index, key, x, y, 48);
                    x += 48;
                }
            };
            switch (fx)
            {
                case fxDrive:
                    choice (s, pDriveType, "c.type", 8, 28, 120);
                    knobs ({ { pDriveAmount, "k.amount" }, { pDriveTone, "k.tone" }, { pDriveMix, "k.mix" } }, 6, 72);
                    break;
                case fxEq:
                    knobs ({ { pEqLow, "k.low" }, { pEqMid, "k.mid" }, { pEqHigh, "k.high" } }, 6, 24);
                    knobs ({ { pEqFreq, "k.freq" } }, 54, 74);
                    break;
                case fxChorus:
                    choice (s, pChorusMode, "c.mode", 8, 28, 120);
                    knobs ({ { pChorusRate, "k.rate" }, { pChorusDepth, "k.depth" }, { pChorusMix, "k.mix" } }, 6, 72);
                    break;
                case fxPhaser:
                    knobs ({ { pPhaserRate, "k.rate" }, { pPhaserDepth, "k.depth" } }, 30, 24);
                    knobs ({ { pPhaserFeedback, "k.feedback" }, { pPhaserMix, "k.mix" } }, 30, 74);
                    break;
                case fxFlanger:
                    knobs ({ { pFlangerRate, "k.rate" }, { pFlangerDepth, "k.depth" } }, 30, 24);
                    knobs ({ { pFlangerFeedback, "k.feedback" }, { pFlangerMix, "k.mix" } }, 30, 74);
                    break;
                case fxTremolo:
                    choice (s, pTremMode, "c.mode", 8, 28, 110);
                    toggle (s, pTremSync, "t.sync", 126, 42, 70);
                    knobs ({ { pTremRate, "k.rate" }, { pTremDepth, "k.depth" } }, 6, 72);
                    choice (s, pTremDiv, "c.division", 108, 76, 86);
                    break;
                case fxRotary:
                    choice (s, pRotarySpeed, "c.speed", 8, 28, 120);
                    knobs ({ { pRotaryBalance, "k.balance" }, { pRotaryDrive, "k.drive" }, { pRotaryMix, "k.mix" } }, 6, 72);
                    break;
                case fxDelay:
                    choice (s, pDelayDiv, "", 6, 24, 84);
                    choice (s, pDelayMod, "", 6, 49, 84);
                    toggle (s, pDelaySync, "t.sync", 94, 25, 106);
                    toggle (s, pDelayPingPong, "t.pingpong", 94, 50, 106);
                    knobs ({ { pDelayTime, "k.time" }, { pDelayFeedback, "k.feedback" }, { pDelayDamp, "k.damp" }, { pDelayMix, "k.mix" } }, 5, 74);
                    break;
                case fxReverb:
                    knobs ({ { pReverbSize, "k.size" }, { pReverbDecay, "k.decay" }, { pReverbDamp, "k.damp" } }, 30, 24);
                    knobs ({ { pReverbPre, "k.predelay" }, { pReverbMix, "k.mix" } }, 54, 74);
                    break;
                case fxComp:
                    knobs ({ { pCompThreshold, "k.threshold" }, { pCompRatio, "k.ratio" }, { pCompMakeup, "k.makeup" } }, 30, 24);
                    knobs ({ { pCompAttack, "k.attack" }, { pCompRelease, "k.release" } }, 54, 74);
                    break;
                default: knobs ({ { pWidthAmount, "k.width" } }, 78, 48); break;
            }
            for (int direction : { -1, 1 })
            {
                auto& arrow = keep (std::make_unique<juce::ArrowButton> ("move", direction < 0 ? 0.5f : 0.0f, theme::textDim));
                s.addAndMakeVisible (arrow);
                arrow.setComponentID (direction < 0 ? "earlier" : "later");
                arrow.setBounds (direction < 0 ? 170 : 186, 6, 11, 11);
                arrow.onClick = [this, fx, direction]
                {
                    for (int slot = 0; slot < kNumFx; ++slot)
                        if (fxAt (slot) == fx)
                        {
                            moveFx (slot, slot + direction);
                            break;
                        }
                };
            }
            s.onDrop = [this, fx] (juce::Point<int> at)
            {
                const int to = juce::jlimit (0, 5, at.x / 205) + 6 * juce::jlimit (0, 1, at.y / 128);
                for (int slot = 0; slot < kNumFx; ++slot)
                    if (fxAt (slot) == fx)
                    {
                        moveFx (slot, to);
                        break;
                    }
            };
        }
        auto& limiter = section (pages[pageFx], "h.limiter", { 5 * 205, 128, 202, 126 }, pLimiterOn);
        knob (limiter, pLimiterCeiling, "k.ceiling", 78, 48);
        placeFx();
    }

    // arpeggiator
    {
        auto& s = section (pages[pageArp], "tab.arp", { 0, 0, 1228, 256 }, pArpOn);
        choice (s, pArpMode, "c.mode", 12, 28, 150);
        choice (s, pArpRate, "c.rate", 172, 28, 100);
        choice (s, pArpMod, "c.modifier", 282, 28, 110);
        toggle (s, pArpLatch, "t.latch", 404, 40, 100);
        knob (s, pArpOctaves, "k.octaves", 520, 24, 60);
        knob (s, pArpGate, "k.gate", 590, 24, 60);
        knob (s, pArpSwing, "k.swing", 660, 24, 60);
        knob (s, pArpLength, "k.steps", 730, 24, 60);
        for (int i = 0; i < kArpSteps; ++i)
        {
            auto& step = keep (std::make_unique<ArpStep> (proc, i, kModColour));
            steps.push_back (&step);
            s.add (step, 10 + i * 75, 80, 74, 150);
        }
        s.add (keep (std::make_unique<Caption> ("h.arpsteps")), 12, 234, 800, 18);
    }

    // voices and input
    {
        auto& s = section (pages[pageVoice], "tab.voice", { 0, 0, 1228, 256 });
        choice (s, pPriority, "c.priority", 20, 40, 190);
        choice (s, pGlideMode, "c.glidemode", 230, 40, 190);
        choice (s, pVelCurve, "c.velcurve", 440, 40, 190);
        choice (s, pChannel, "c.channel", 650, 40, 190);
        knob (s, pBendRange, "k.bend", 70, 100, 80);
        knob (s, pTune, "k.tune", 280, 100, 80);
        knob (s, pVelAmount, "k.velamt", 490, 100, 80);
        knob (s, pInputLevel, "k.input", 700, 100, 80);
        toggle (s, pInputFilter, "t.inputfilter", 880, 118, 260);
    }

    content.addAndMakeVisible (keyboard);
    keyboard.setBounds (6, 726, 1228, 70);

    finishSetup();
    startTimerHz (30);
}

SynthEditor::~SynthEditor()
{
    stopTimer();
    content.setLookAndFeel (nullptr);
}

void SynthEditor::showEnvelope (int index)
{
    envTabs.setSelected (index);
    for (int i = 0; i < kEnvCount; ++i)
        envPages[(size_t) i]->setVisible (i == index);
}

void SynthEditor::showPage (int page)
{
    tabs.setSelected (page, true);
    if (tabs.onChange)
        tabs.onChange (page);
}

int SynthEditor::fxAt (int slot) const
{
    return shownOrder[(size_t) slot];
}

void SynthEditor::placeFx()
{
    std::array<bool, kNumFx> used {};
    int count = 0;
    for (int i = 0; i < kNumFx; ++i)
    {
        const int fx = juce::jlimit (0, kNumFx - 1, (int) proc.value (pFxOrder + i));
        if (! used[(size_t) fx])
        {
            used[(size_t) fx] = true;
            shownOrder[(size_t) count++] = fx;
        }
    }
    for (int i = 0; i < kNumFx; ++i)
        if (! used[(size_t) i])
            shownOrder[(size_t) count++] = i;
    for (int slot = 0; slot < kNumFx; ++slot)
        if (auto* s = fxSections[(size_t) shownOrder[(size_t) slot]])
            s->setTopLeftPosition ((slot % 6) * 205, (slot / 6) * 128);
}

void SynthEditor::moveFx (int slot, int to)
{
    to = juce::jlimit (0, kNumFx - 1, to);
    if (to == slot)
        return;
    auto order = shownOrder;
    const int fx = order[(size_t) slot];
    if (to > slot)
        std::rotate (order.begin() + slot, order.begin() + slot + 1, order.begin() + to + 1);
    else
        std::rotate (order.begin() + to, order.begin() + slot, order.begin() + slot + 1);
    juce::ignoreUnused (fx);
    for (int i = 0; i < kNumFx; ++i)
    {
        auto* p = proc.getState().getParameter (paramId (pFxOrder + i));
        const float v = p->convertTo0to1 ((float) order[(size_t) i]);
        if (std::abs (p->getValue() - v) > 1.0e-4f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (v);
            p->endChangeGesture();
        }
    }
    placeFx();
}

void SynthEditor::timerCallback()
{
    for (auto* d : displays)
        d->refresh();
    for (auto* s : steps)
        s->refresh();
    placeFx();
    keyboard.refresh();
    for (int c = 0; c < 2; ++c)
        meter->setValue (c, juce::jmax (-100.0f, proc.getMeters().take (c)));
}
} // namespace ofx::synth
