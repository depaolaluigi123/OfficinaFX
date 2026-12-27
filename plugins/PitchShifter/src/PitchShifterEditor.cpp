#include "PitchShifterEditor.h"

#include "PitchShifterIds.h"

namespace ofx::pitchshifter
{
using namespace gui::theme;

PitchShifterEditor::PitchShifterEditor (PitchShifterProcessor& p)
    : OfxEditorBase (p, 1000, 568), proc (p), header (p.getState(), p.getPresets(), "Pitch Shifter", copper)
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1000, 40);

    auto addPanel = [&] (const char* key, int x, int y, int w, int h)
    {
        panels.push_back (std::make_unique<gui::OfxPanel> (key, copper));
        content.addAndMakeVisible (*panels.back());
        panels.back()->setBounds (x, y, w, h);
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, std::vector<juce::Component*>* group)
    {
        knobs.push_back (std::make_unique<gui::OfxKnob> (st, id, key, copper));
        if (juce::String (key).containsIgnoreCase ("pan"))
            knobs.back()->setDoubleClickValue (0.0); // a pan always returns to the centre on double click
        content.addAndMakeVisible (*knobs.back());
        knobs.back()->setBounds (x, y, 60, 84);
        if (group != nullptr)
            group->push_back (knobs.back().get());
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w, std::vector<juce::Component*>* group)
    {
        toggles.push_back (std::make_unique<gui::OfxToggle> (st, id, key, copper));
        content.addAndMakeVisible (*toggles.back());
        toggles.back()->setBounds (x, y, w, 24);
        if (group != nullptr)
            group->push_back (toggles.back().get());
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        choices.push_back (std::make_unique<gui::OfxChoice> (st, id, key));
        content.addAndMakeVisible (*choices.back());
        choices.back()->setBounds (x, y, w, 40);
    };

    addPanel ("panel.mode", 8, 48, 330, 120);
    choice (ids::mode, "c.mode", 20, 76, 96);
    choice (ids::quality, "c.quality", 124, 76, 116);
    toggle (ids::formant, "t.formant", 20, 128, 150, nullptr);
    knob (ids::formantShift, "k.formantShift", 256, 70, nullptr);
    formantCtrls = { toggles.back().get(), knobs.back().get() };

    addPanel ("panel.shift", 346, 48, 390, 120);
    knob (ids::semitones, "k.semitones", 360, 70, &shiftGroup);
    knob (ids::cents, "k.cents", 430, 70, &shiftGroup);
    knob (ids::mix, "k.mix", 500, 70, &shiftGroup);
    intervalLabel.setJustificationType (juce::Justification::centred);
    intervalLabel.setFont (juce::Font (13.0f, juce::Font::bold));
    intervalLabel.setColour (juce::Label::textColourId, text);
    content.addAndMakeVisible (intervalLabel);
    intervalLabel.setBounds (570, 88, 156, 48);

    addPanel ("panel.output", 744, 48, 248, 120);
    knob (ids::animation, "k.animation", 756, 70, &harmonyGroup);
    knob (ids::outGain, "k.outGain", 826, 70, nullptr);
    toggle (ids::link, "t.link", 896, 100, 92, &harmonyGroup);

    addPanel ("panel.scale", 8, 176, 984, 60);
    toggle (ids::followScale, "t.followScale", 110, 196, 170, nullptr);
    auto menu = [&] (const char* id, int x, int w, const char* key)
    {
        choices.push_back (std::make_unique<gui::OfxChoice> (st, id, key));
        content.addAndMakeVisible (*choices.back());
        choices.back()->setBounds (x, 184, w, 44);
        scaleCtrls.push_back (choices.back().get());
    };
    menu (ids::scaleKey, 292, 90, "c.scaleKey");
    menu (ids::scaleType, 394, 190, "c.scaleType");
    hintLabel.setFont (juce::Font (12.0f));
    hintLabel.setColour (juce::Label::textColourId, textDim);
    content.addAndMakeVisible (hintLabel);
    hintLabel.setBounds (600, 196, 386, 28);
    scaleCtrls.push_back (&hintLabel);

    // direct + six voices
    constexpr int top = 244, dy = top - 176;
    addPanel ("panel.direct", 8, top, 134, 316);
    toggle (ids::direct, "t.direct", 16, 202 + dy, 118, &harmonyGroup);
    knob (ids::directLevel, "k.level", 16, 230 + dy, &harmonyGroup);
    knob (ids::directPan, "k.pan", 80, 230 + dy, &harmonyGroup);
    knob (ids::directDelay, "k.delay", 16, 318 + dy, &harmonyGroup);
    for (int k = 1; k <= ids::kVoices; ++k)
    {
        const int x = 8 + k * 138;
        addPanel (("panel.v" + juce::String (k)).toRawUTF8(), x, top, 134, 316);
        toggle (ids::voice (ids::vOn, k), "t.on", x + 8, 202 + dy, 66, &harmonyGroup);
        auto& shown = voiceInterval[(size_t) k - 1];
        shown.setJustificationType (juce::Justification::centredRight);
        shown.setFont (juce::Font (13.0f, juce::Font::bold));
        shown.setColour (juce::Label::textColourId, copper);
        content.addAndMakeVisible (shown);
        shown.setBounds (x + 72, 202 + dy, 60, 24);
        knob (ids::voice (ids::vPitch, k), "k.pitch", x + 8, 230 + dy, &harmonyGroup);
        knob (ids::voice (ids::vCents, k), "k.cents", x + 68, 230 + dy, &harmonyGroup);
        knob (ids::voice (ids::vLevel, k), "k.level", x + 8, 318 + dy, &harmonyGroup);
        knob (ids::voice (ids::vPan, k), "k.pan", x + 68, 318 + dy, &harmonyGroup);
        knob (ids::voice (ids::vDelay, k), "k.delay", x + 8, 406 + dy, &harmonyGroup);
        knob (ids::voice (ids::vFormant, k), "k.formant", x + 68, 406 + dy, &harmonyGroup);
        voiceFormantCtrls.push_back (knobs.back().get());
    }
    finishSetup();
    startTimerHz (30);
    timerCallback();
}

PitchShifterEditor::~PitchShifterEditor()
{
    stopTimer();
}

void PitchShifterEditor::setGroupEnabled (const std::vector<juce::Component*>& group, bool on)
{
    for (auto* c : group)
    {
        c->setEnabled (on);
        c->setAlpha (on ? 1.0f : 0.35f);
    }
}

static juce::String intervalText (int semis, int cents)
{
    const int a = std::abs (semis);
    const int oct = a / 12, rem = a % 12;
    juce::String name = ofx::tr ("iv." + juce::String (rem == 0 && oct > 0 ? 12 : rem));
    if (oct > 0 && rem != 0)
        name << " +" << oct << " " << ofx::tr ("iv.oct");
    else if (oct > 1)
        name << " x" << oct;
    juce::String s = (semis >= 0 ? "+" : "-") + juce::String (a) + " st";
    if (cents != 0)
        s << " " << (cents > 0 ? "+" : "") << cents << " ct";
    if (semis != 0)
        s << "\n" << name << " " << ofx::tr (semis > 0 ? "iv.up" : "iv.down");
    else
        s << "\n" << name;
    return s;
}

void PitchShifterEditor::timerCallback()
{
    proc.applyPendingLatency();
    auto& st = proc.getState();
    const int mode = (int) std::lround (st.getRawParameterValue (ids::mode)->load());
    const int quality = (int) std::lround (st.getRawParameterValue (ids::quality)->load());
    if (mode != shownMode || quality != shownQuality)
    {
        shownMode = mode;
        shownQuality = quality;
        setGroupEnabled (shiftGroup, mode == kShift);
        setGroupEnabled (harmonyGroup, mode == kHarmony);
        for (auto& l : voiceInterval)
            l.setAlpha (mode == kHarmony ? 1.0f : 0.35f);
        // formant processing exists in High quality only
        setGroupEnabled (formantCtrls, quality != kLowLatency);
        if (quality == kLowLatency)
            setGroupEnabled (voiceFormantCtrls, false);
    }
    const bool follow = st.getRawParameterValue (ids::followScale)->load() > 0.5f;
    if ((int) follow != shownFollow)
    {
        shownFollow = follow;
        setGroupEnabled (scaleCtrls, follow);
    }
    // with the scale followed the processor tells what is sounding; otherwise it is the knob
    auto semis = [&] (const char* id, int slot)
    {
        return follow ? proc.getSoundingInterval (slot) : (int) std::lround (st.getRawParameterValue (id)->load());
    };
    for (int k = 1; k <= ids::kVoices; ++k)
    {
        const int v = semis (ids::voice (ids::vPitch, k), k);
        voiceInterval[(size_t) k - 1].setText ((v > 0 ? "+" : "") + juce::String (v) + " st", juce::dontSendNotification);
    }
    hintLabel.setText (ofx::tr ("l.scaleHint"), juce::dontSendNotification);
    intervalLabel.setText (intervalText (semis (ids::semitones, 0),
                                         (int) std::lround (st.getRawParameterValue (ids::cents)->load())),
                           juce::dontSendNotification);
}
} // namespace ofx::pitchshifter
