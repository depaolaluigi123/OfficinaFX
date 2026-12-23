#include "VocoderEditor.h"

#include "VocoderIds.h"

namespace ofx::vocoder
{
using namespace gui::theme;

void BandView::paint (juce::Graphics& g)
{
    const int n = proc.getNumBands();
    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth() / (float) kMaxBands;
    const float x0 = r.getX() + 0.5f * (kMaxBands - n) * w;
    for (int b = 0; b < n; ++b)
    {
        const float db = juce::jlimit (-80.0f, 0.0f, proc.getBandLevelDb (b));
        const float h = r.getHeight() * (db + 80.0f) / 80.0f;
        g.setColour (juce::Colour (meterLow).interpolatedWith (meterMid, juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 50.0f)));
        g.fillRoundedRectangle (x0 + b * w + 1.0f, r.getBottom() - h, w - 2.0f, h, 1.5f);
    }
    g.setColour (border);
    g.drawHorizontalLine ((int) r.getBottom() - 1, r.getX(), r.getRight());
}

VocoderEditor::VocoderEditor (VocoderProcessor& p)
    : OfxEditorBase (p, 1000, 660), proc (p), header (p.getState(), p.getPresets(), "Vocoder", sage), bandView (p),
      meter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1000, 40);

    auto addPanel = [&] (const char* key, int x, int y, int w, int h)
    {
        panels.push_back (std::make_unique<gui::OfxPanel> (key, sage));
        content.addAndMakeVisible (*panels.back());
        panels.back()->setBounds (x, y, w, h);
    };
    auto knob = [&] (const char* id, const juce::String& key, int x, int y)
    {
        knobs.push_back (std::make_unique<gui::OfxKnob> (st, id, key, sage));
        content.addAndMakeVisible (*knobs.back());
        knobs.back()->setBounds (x, y, 60, 84);
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y)
    {
        toggles.push_back (std::make_unique<gui::OfxToggle> (st, id, key, sage));
        content.addAndMakeVisible (*toggles.back());
        toggles.back()->setBounds (x, y, 76, 24);
    };

    addPanel ("panel.bands", 8, 48, 984, 96);
    content.addAndMakeVisible (bandView);
    bandView.setBounds (18, 74, 964, 62);

    addPanel ("panel.analysis", 8, 152, 232, 244);
    knob (ids::bands, "k.bands", 16, 178);
    knob (ids::formantShift, "k.formantShift", 86, 178);
    knob (ids::smoothing, "k.smoothing", 156, 178);
    knob (ids::release, "k.release", 16, 276);
    knob (ids::spread, "k.spread", 86, 276);
    knob (ids::sustain, "k.sustain", 156, 276);

    addPanel ("panel.carrier", 248, 152, 300, 244);
    choices.push_back (std::make_unique<gui::OfxChoice> (st, ids::synthWave, "c.synthWave"));
    content.addAndMakeVisible (*choices.back());
    choices.back()->setBounds (258, 178, 120, 40);
    knob (ids::tune, "k.tune", 256, 226);
    knob (ids::detune, "k.detune", 326, 226);
    knob (ids::pulseWidth, "k.pulseWidth", 396, 226);
    knob (ids::synthLevel, "k.synthLevel", 466, 226);
    knob (ids::noiseMix, "k.noiseMix", 256, 314);
    knob (ids::noiseFilter, "k.noiseFilter", 326, 314);
    knob (ids::scLevel, "k.scLevel", 396, 314);

    addPanel ("panel.mix", 556, 152, 330, 244);
    const char* mixIds[3] = { ids::modulatorMix, ids::carrierMix, ids::vocoderMix };
    const char* mixKeys[3] = { "k.modMix", "k.carMix", "k.vocMix" };
    const char* muteIds[3] = { ids::muteMod, ids::muteCar, ids::muteVoc };
    const char* soloIds[3] = { ids::soloMod, ids::soloCar, ids::soloVoc };
    for (int c = 0; c < 3; ++c)
    {
        const int x = 564 + c * 80;
        knob (mixIds[c], mixKeys[c], x, 178);
        toggle (muteIds[c], "t.mute", x, 270);
        toggle (soloIds[c], "t.solo", x, 298);
    }
    knob (ids::outGain, "k.outGain", 804, 178);

    addPanel ("panel.out", 894, 152, 98, 244);
    content.addAndMakeVisible (meter);
    meter.setBounds (904, 180, 78, 208);

    addPanel ("panel.voices", 8, 404, 520, 118);
    for (int k = 1; k <= kFixedVoices; ++k)
        knob (ids::voicePitch (k), "k.note" + juce::String (k), 16 + (k - 1) * 63, 430);

    addPanel ("panel.eq", 8, 530, 984, 118);
    for (int k = 1; k <= kEqBands; ++k)
    {
        const int x = 16 + (k - 1) * 196;
        knob (ids::eqGain (k), "k.eqg" + juce::String (k), x, 556);
        knob (ids::eqFreq (k), "k.eqf" + juce::String (k), x + 62, 556);
        knob (ids::eqQ (k), "k.eqq" + juce::String (k), x + 124, 556);
    }

    finishSetup();
    startTimerHz (30);
}

VocoderEditor::~VocoderEditor()
{
    stopTimer();
}

void VocoderEditor::timerCallback()
{
    bandView.repaint();
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::vocoder
