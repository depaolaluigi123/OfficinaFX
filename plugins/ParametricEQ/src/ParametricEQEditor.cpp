#include "ParametricEQEditor.h"

#include <ofx/core/ParamHelpers.h>
#include <ofx/dsp/Math.h>

#include <cmath>

namespace ofx::parametriceq
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour accent { 0xff5bb5c4 }; // ParametricEQ accent: teal

    juce::String typeKey (int type)
    {
        static const char* const names[] = { "Bell", "Low shelf", "High shelf", "Low cut", "High cut",
                                             "Notch", "Band-pass", "Tilt shelf", "All pass" };
        return juce::String ("choice.") + names[juce::jlimit (0, kNumBandTypes - 1, type)];
    }

    void setParamReal (juce::AudioProcessorValueTreeState& st, const char* id, float real)
    {
        if (auto* p = st.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (real));
    }
} // namespace

juce::Colour bandColour (int band0)
{
    return juce::Colour::fromHSV (std::fmod ((float) band0 * 0.61803f + 0.08f, 1.0f), 0.55f, 0.95f, 1.0f);
}

// =========================================================================================== display
ParametricEQDisplay::ParametricEQDisplay (ParametricEQProcessor& p) : proc (p)
{
    proc.readSnapshot (snap);
    fs = proc.getCurrentSampleRate();

    const juce::String pm = juce::String::fromUTF8 ("\xc2\xb1");
    rangeBox.addItem (pm + "6 dB", 1);
    rangeBox.addItem (pm + "12 dB", 2);
    rangeBox.addItem (pm + "18 dB", 3);
    rangeBox.addItem (pm + "30 dB", 4);
    rangeBox.setSelectedId (3, juce::dontSendNotification);
    rangeBox.onChange = [this]
    {
        static const int values[] = { 6, 12, 18, 30 };
        rangeDb = values[juce::jlimit (0, 3, rangeBox.getSelectedId() - 1)];
        lastGeneration = 0;
        refresh();
    };
    addAndMakeVisible (rangeBox);
    for (int i = 0; i < kNumBands; ++i)
        if (snap.b[i].on)
        {
            selected = i;
            break;
        }
}

void ParametricEQDisplay::resized()
{
    rangeBox.setBounds (getWidth() - 74, 10, 66, 20);
}

juce::Rectangle<float> ParametricEQDisplay::plot() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (34.0f).withTrimmedRight (8.0f).withTrimmedTop (8.0f).withTrimmedBottom (18.0f);
}

float ParametricEQDisplay::freqToX (double hz) const
{
    const auto r = plot();
    return r.getX() + freqScale.toNorm (hz) * r.getWidth();
}

double ParametricEQDisplay::xToFreq (float x) const
{
    const auto r = plot();
    return freqScale.fromNorm ((x - r.getX()) / juce::jmax (1.0f, r.getWidth()));
}

float ParametricEQDisplay::dbToY (double db) const
{
    const auto r = plot();
    return r.getCentreY() - (float) (db / rangeDb) * r.getHeight() * 0.5f;
}

double ParametricEQDisplay::yToDb (float y) const
{
    const auto r = plot();
    return (double) (r.getCentreY() - y) / (0.5 * r.getHeight()) * rangeDb;
}

float ParametricEQDisplay::spectrumToY (float db) const
{
    static const float ranges[] = { 60.0f, 90.0f, 120.0f };
    const float range = ranges[juce::jlimit (0, 2, snap.g.analyzerRange)];
    const auto r = plot();
    return r.getBottom() - juce::jlimit (0.0f, 1.0f, (db + range) / range) * r.getHeight();
}

juce::Point<float> ParametricEQDisplay::nodePosition (int band) const
{
    const auto& bp = snap.b[band];
    const double g = typeHasGain (bp.type) ? scaledGainDb (bp.gain, snap.g.gainScale) : 0.0;
    return { freqToX (bp.freq), dbToY (g) };
}

int ParametricEQDisplay::bandAt (juce::Point<float> p, float radius) const
{
    int best = -1;
    float bestDistance = radius;
    for (int i = 0; i < kNumBands; ++i)
    {
        if (! snap.b[i].on)
            continue;
        const float d = nodePosition (i).getDistanceFrom (p) - (i == selected ? 1.5f : 0.0f);
        if (d <= bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

juce::String ParametricEQDisplay::noteName (double hz)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (hz <= 0.0)
        return {};
    const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0);
    const int n = (int) std::lround (midi);
    const int cents = (int) std::lround ((midi - n) * 100.0);
    const int octave = (int) std::floor (n / 12.0) - 1;
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (octave) + " " + (cents >= 0 ? "+" : "") + juce::String (cents)
           + " ct";
}

void ParametricEQDisplay::setSelected (int band)
{
    selected = juce::jlimit (0, kNumBands - 1, band);
    lastGeneration = 0;
    repaint();
}

void ParametricEQDisplay::setParam (int band, int param, float realValue)
{
    setParamReal (proc.getState(), ids::band (band, param), realValue);
}

void ParametricEQDisplay::beginGestures (int band, bool begin)
{
    for (int p : { (int) bpFreq, (int) bpGain })
        if (auto* prm = proc.getState().getParameter (ids::band (band, p)))
        {
            if (begin)
                prm->beginChangeGesture();
            else
                prm->endChangeGesture();
        }
}

void ParametricEQDisplay::rebuildCurves()
{
    const auto mode = snap.g.phaseMode == kZeroLatency ? DesignMode::Bilinear : DesignMode::Matched;
    SectionSet list[kNumBands];
    int count = 0;
    for (int i = 0; i < kNumBands; ++i)
    {
        active[i] = snap.b[i].on;
        if (! snap.b[i].on)
            continue;
        designBand (makeSpec (snap.b[i], snap.g.gainScale), fs, mode, sets[i]);
        list[count++] = sets[i];
    }

    const auto r = plot();
    curvePath.clear();
    selectedPath.clear();
    if (r.getWidth() < 4.0f)
        return;
    bool first = true;
    for (float x = r.getX(); x <= r.getRight() + 0.5f; x += 2.0f)
    {
        const double hz = xToFreq (x);
        const float y = juce::jlimit (r.getY(), r.getBottom(), dbToY (totalResponseDb (list, count, fs, hz)));
        if (first)
            curvePath.startNewSubPath (x, y);
        else
            curvePath.lineTo (x, y);
        first = false;
    }
    if (snap.b[selected].on)
    {
        first = true;
        for (float x = r.getX(); x <= r.getRight() + 0.5f; x += 2.0f)
        {
            const double hz = xToFreq (x);
            const float y = juce::jlimit (r.getY(), r.getBottom(), dbToY (setMagnitudeDb (sets[selected], fs, hz)));
            if (first)
                selectedPath.startNewSubPath (x, y);
            else
                selectedPath.lineTo (x, y);
            first = false;
        }
        selectedPath.lineTo (r.getRight(), dbToY (0.0));
        selectedPath.lineTo (r.getX(), dbToY (0.0));
        selectedPath.closeSubPath();
    }
}

void ParametricEQDisplay::refresh()
{
    proc.readSnapshot (snap);
    fs = proc.getCurrentSampleRate();
    const uint32_t gen = proc.getParameterGeneration();
    const auto r = plot();
    if (gen != lastGeneration || r != lastPlot)
    {
        lastGeneration = gen;
        lastPlot = r;
        rebuildCurves();
    }

    proc.updateAnalysers();
    const bool wantPre = snap.g.analyzer == 1 || snap.g.analyzer == 3;
    const bool wantPost = snap.g.analyzer == 2 || snap.g.analyzer == 3;
    if (wantPre)
        proc.getAnalyserSpectrum (false, preDb, preFs);
    else
        preDb.clear();
    if (wantPost)
        proc.getAnalyserSpectrum (true, postDb, postFs);
    else
        postDb.clear();
    repaint();
}

juce::Path ParametricEQDisplay::spectrumPath (const std::vector<float>& db, double sampleRate, bool closed) const
{
    juce::Path p;
    const auto r = plot();
    const int numBins = (int) db.size();
    if (numBins < 2 || r.getWidth() < 2.0f)
        return p;
    const double binHz = sampleRate * 0.5 / (numBins - 1);
    const int columns = (int) r.getWidth();
    bool started = false;
    float lastX = r.getX();
    for (int c = 0; c < columns; ++c)
    {
        const double f0 = freqScale.fromNorm ((float) c / (float) columns);
        const double f1 = freqScale.fromNorm ((float) (c + 1) / (float) columns);
        const int b0 = juce::jlimit (0, numBins - 1, (int) std::floor (f0 / binHz));
        const int b1 = juce::jlimit (b0, numBins - 1, (int) std::ceil (f1 / binHz));
        float v = -1000.0f;
        for (int b = b0; b <= b1; ++b)
            v = juce::jmax (v, db[(size_t) b]);
        const float y = spectrumToY (v);
        lastX = r.getX() + (float) c;
        if (! started)
        {
            if (closed)
            {
                p.startNewSubPath (lastX, r.getBottom());
                p.lineTo (lastX, y);
            }
            else
                p.startNewSubPath (lastX, y);
            started = true;
        }
        else
            p.lineTo (lastX, y);
    }
    if (started && closed)
    {
        p.lineTo (lastX, r.getBottom());
        p.closeSubPath();
    }
    return p;
}

void ParametricEQDisplay::paint (juce::Graphics& g)
{
    const auto r = plot();
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);

    // grid
    g.setFont (juce::Font (9.0f));
    static const double lines[] = { 20, 30, 50, 100, 200, 300, 500, 1000, 2000, 3000, 5000, 10000, 20000 };
    for (double f : lines)
    {
        const float x = freqToX (f);
        const bool major = f == 20 || f == 50 || f == 100 || f == 200 || f == 500 || f == 1000 || f == 2000 || f == 5000
                           || f == 10000 || f == 20000;
        g.setColour (border.withAlpha (major ? 0.8f : 0.35f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        if (major)
        {
            g.setColour (textDim);
            const juce::String label = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);
            g.drawText (label, (int) x - 14, (int) r.getBottom() + 2, 28, 12, juce::Justification::centred, false);
        }
    }
    const int step = rangeDb / 3;
    for (int db = -rangeDb; db <= rangeDb; db += step)
    {
        const float y = dbToY (db);
        g.setColour (border.withAlpha (db == 0 ? 1.0f : 0.5f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), 0, (int) y - 6, 30, 12, juce::Justification::centredRight, false);
    }

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());

    if (! preDb.empty())
    {
        g.setColour (textDim.withAlpha (0.22f));
        g.fillPath (spectrumPath (preDb, preFs, true));
    }
    if (! postDb.empty())
    {
        g.setColour (accent.withAlpha (0.22f));
        g.fillPath (spectrumPath (postDb, postFs, true));
        g.setColour (accent.withAlpha (0.8f));
        g.strokePath (spectrumPath (postDb, postFs, false), juce::PathStrokeType (1.2f));
    }

    if (snap.b[selected].on)
    {
        g.setColour (bandColour (selected).withAlpha (0.2f));
        g.fillPath (selectedPath);
    }
    g.setColour (text);
    g.strokePath (curvePath, juce::PathStrokeType (1.8f));
    g.restoreState();

    // nodes
    g.setFont (juce::Font (9.0f, juce::Font::bold));
    for (int i = 0; i < kNumBands; ++i)
    {
        if (! snap.b[i].on)
            continue;
        auto p = nodePosition (i);
        p.x = juce::jlimit (r.getX(), r.getRight(), p.x);
        p.y = juce::jlimit (r.getY(), r.getBottom(), p.y);
        const float rad = i == selected ? 8.5f : 7.0f;
        g.setColour (bandColour (i));
        g.fillEllipse (p.x - rad, p.y - rad, 2 * rad, 2 * rad);
        if (snap.b[i].dyn && typeSupportsDynamics (snap.b[i].type))
        {
            g.setColour (text);
            g.drawEllipse (p.x - rad - 3, p.y - rad - 3, 2 * rad + 6, 2 * rad + 6, 1.0f);
        }
        g.setColour (i == selected ? text : background);
        g.drawEllipse (p.x - rad, p.y - rad, 2 * rad, 2 * rad, 1.5f);
        g.setColour (background);
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - rad, p.y - rad, 2 * rad, 2 * rad),
                    juce::Justification::centred, false);
    }

    // readouts
    g.setFont (juce::Font (11.0f));
    if (hovering)
    {
        g.setColour (text);
        g.drawText (core::formatFrequency ((float) hoverHz) + "   " + noteName (hoverHz), (int) r.getX() + 6, (int) r.getY() + 4,
                    260, 14, juce::Justification::centredLeft, false);
    }
    bool anyDynamic = false;
    for (const auto& bp : snap.b)
        anyDynamic = anyDynamic || (bp.on && bp.dyn && typeSupportsDynamics (bp.type));
    if (snap.g.phaseMode == kLinear && anyDynamic)
    {
        g.setColour (juce::Colour (0xffd9b44a));
        g.drawText (tr ("note.linearDyn"), (int) r.getX() + 6, (int) r.getBottom() - 18, 420, 14, juce::Justification::centredLeft, false);
    }

    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
}

void ParametricEQDisplay::mouseDown (const juce::MouseEvent& e)
{
    const int hit = bandAt (e.position);
    if (hit < 0)
        return;
    selected = hit;
    dragging = hit;
    beginGestures (hit, true);
    if (onSelect)
        onSelect (hit);
    lastGeneration = 0;
    repaint();
}

void ParametricEQDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;
    const auto& bp = snap.b[dragging];
    const double hz = juce::jlimit (10.0, 30000.0, xToFreq (e.position.x));
    setParam (dragging, bpFreq, (float) hz);
    if (typeHasGain (bp.type) && std::abs (snap.g.gainScale) >= 5.0f)
    {
        const double shown = juce::jlimit ((double) -rangeDb, (double) rangeDb, yToDb (e.position.y));
        setParam (dragging, bpGain, (float) juce::jlimit (-30.0, 30.0, shown * 100.0 / snap.g.gainScale));
    }
    hoverHz = hz;
    hovering = true;
}

void ParametricEQDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        beginGestures (dragging, false);
    dragging = -1;
}

void ParametricEQDisplay::mouseMove (const juce::MouseEvent& e)
{
    hovering = plot().contains (e.position);
    hoverHz = xToFreq (e.position.x);
}

void ParametricEQDisplay::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
}

void ParametricEQDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int hit = bandAt (e.position);
    if (hit >= 0)
    {
        setParam (hit, bpOn, 0.0f);
        return;
    }
    if (! plot().contains (e.position))
        return;
    int freeBand = -1;
    for (int i = 0; i < kNumBands && freeBand < 0; ++i)
        if (! snap.b[i].on)
            freeBand = i;
    if (freeBand < 0)
        return;
    setParam (freeBand, bpType, (float) kBell);
    setParam (freeBand, bpFreq, (float) juce::jlimit (10.0, 30000.0, xToFreq (e.position.x)));
    const double shown = juce::jlimit ((double) -rangeDb, (double) rangeDb, yToDb (e.position.y));
    setParam (freeBand, bpGain, (float) juce::jlimit (-30.0, 30.0, std::abs (snap.g.gainScale) >= 5.0f ? shown * 100.0 / snap.g.gainScale : 0.0));
    setParam (freeBand, bpQ, 1.0f);
    setParam (freeBand, bpSlope, 1.0f);
    setParam (freeBand, bpPlace, (float) kStereo);
    setParam (freeBand, bpDyn, 0.0f);
    setParam (freeBand, bpOn, 1.0f);
    selected = freeBand;
    if (onSelect)
        onSelect (freeBand);
    lastGeneration = 0;
}

void ParametricEQDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    int index = bandAt (e.position, 16.0f);
    if (index < 0)
        index = snap.b[selected].on ? selected : -1;
    if (index < 0)
        return;
    const float q = snap.b[index].q * std::pow (1.2f, wheel.deltaY * (wheel.isReversed ? -4.0f : 4.0f));
    setParam (index, bpQ, juce::jlimit (0.025f, 40.0f, q));
}

// ========================================================================================== strip
BandStrip::BandStrip (ParametricEQProcessor& p) : proc (p)
{
    proc.readSnapshot (snap);
}

void BandStrip::setSelected (int band)
{
    selected = band;
    repaint();
}

void BandStrip::refresh()
{
    proc.readSnapshot (snap);
    repaint();
}

int BandStrip::cellAt (juce::Point<int> p) const
{
    const int w = getWidth() / kNumBands;
    return w > 0 ? juce::jlimit (0, kNumBands - 1, p.x / w) : 0;
}

void BandStrip::paint (juce::Graphics& g)
{
    const float w = (float) getWidth() / kNumBands;
    for (int i = 0; i < kNumBands; ++i)
    {
        const auto& bp = snap.b[i];
        const auto cell = juce::Rectangle<float> (i * w, 0.0f, w, (float) getHeight()).reduced (1.5f);
        g.setColour (i == selected ? panelRaised : panel);
        g.fillRoundedRectangle (cell, 4.0f);
        g.setColour (i == selected ? bandColour (i) : border);
        g.drawRoundedRectangle (cell, 4.0f, i == selected ? 1.6f : 1.0f);

        const auto colour = bandColour (i).withAlpha (bp.on ? 1.0f : 0.3f);
        g.setColour (colour);
        g.fillEllipse (cell.getX() + 5.0f, cell.getY() + 5.0f, 10.0f, 10.0f);
        g.setColour (bp.on ? text : textDim);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1), (int) cell.getX() + 18, (int) cell.getY() + 3, (int) cell.getWidth() - 20, 14,
                    juce::Justification::centredLeft, false);
        g.setFont (juce::Font (9.5f));
        g.setColour (bp.on ? textDim : textDim.withAlpha (0.5f));
        g.drawFittedText (tr (typeKey (bp.type)), (int) cell.getX() + 3, (int) cell.getY() + 18, (int) cell.getWidth() - 6, 12,
                          juce::Justification::centred, 1);
        g.drawText (core::formatFrequency (bp.freq), (int) cell.getX() + 2, (int) cell.getY() + 31, (int) cell.getWidth() - 4, 12,
                    juce::Justification::centred, false);
    }
}

void BandStrip::mouseDown (const juce::MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    selected = i;
    if (e.x - (int) (i * (float) getWidth() / kNumBands) < 18 && e.y < 20)
        setParamReal (proc.getState(), ids::band (i, bpOn), snap.b[i].on ? 0.0f : 1.0f);
    if (onSelect)
        onSelect (i);
    repaint();
}

void BandStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    setParamReal (proc.getState(), ids::band (i, bpOn), snap.b[i].on ? 0.0f : 1.0f);
}

// ====================================================================================== band panel
BandPanel::BandPanel (juce::AudioProcessorValueTreeState& s) : state (s)
{
    auto setupKnob = [this] (Knob& k, const juce::String& key)
    {
        k.key = key;
        k.label.setText (tr (key), juce::dontSendNotification);
        k.label.setFont (juce::Font (11.0f));
        k.label.setColour (juce::Label::textColourId, textDim);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setInterceptsMouseClicks (false, false);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k.slider.setVelocityModeParameters (1.0, 1, 0.0, false, juce::ModifierKeys::ctrlModifier);
        k.slider.setMouseDragSensitivity (180);
        addAndMakeVisible (k.label);
        addAndMakeVisible (k.slider);
    };
    setupKnob (freq, "bp.freq");
    setupKnob (gain, "bp.gain");
    setupKnob (q, "bp.q");
    setupKnob (thr, "bp.thr");
    setupKnob (range, "bp.range");
    setupKnob (attack, "bp.attack");
    setupKnob (release, "bp.release");

    auto setupCombo = [this] (Combo& c, const juce::String& key, std::initializer_list<const char*> items)
    {
        c.key = key;
        for (auto* i : items)
            c.english.add (i);
        c.label.setText (tr (key), juce::dontSendNotification);
        c.label.setFont (juce::Font (10.0f));
        c.label.setColour (juce::Label::textColourId, textDim);
        c.label.setInterceptsMouseClicks (false, false);
        fillCombo (c);
        addAndMakeVisible (c.label);
        addAndMakeVisible (c.box);
    };
    setupCombo (typeBox, "bp.type", { "Bell", "Low shelf", "High shelf", "Low cut", "High cut", "Notch", "Band-pass", "Tilt shelf", "All pass" });
    setupCombo (slopeBox, "bp.slope", { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "30 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" });
    setupCombo (placeBox, "bp.place", { "Stereo", "Left", "Right", "Mid", "Side" });

    onButton.setButtonText (tr ("bp.on"));
    dynButton.setButtonText (tr ("bp.dyn"));
    addAndMakeVisible (onButton);
    addAndMakeVisible (dynButton);
    bind (0);
}

BandPanel::~BandPanel() = default;

void BandPanel::fillCombo (Combo& c)
{
    const int current = c.box.getSelectedItemIndex();
    c.box.clear (juce::dontSendNotification);
    for (int i = 0; i < c.english.size(); ++i)
    {
        const auto key = "choice." + c.english[i];
        c.box.addItem (core::Translations::get().contains (key) ? tr (key) : c.english[i], i + 1);
    }
    c.box.setSelectedItemIndex (juce::jmax (0, current), juce::dontSendNotification);
}

void BandPanel::languageChanged()
{
    for (auto* c : { &typeBox, &slopeBox, &placeBox })
    {
        c->label.setText (tr (c->key), juce::dontSendNotification);
        fillCombo (*c);
    }
    for (auto* k : { &freq, &gain, &q, &thr, &range, &attack, &release })
        k->label.setText (tr (k->key), juce::dontSendNotification);
    onButton.setButtonText (tr ("bp.on"));
    dynButton.setButtonText (tr ("bp.dyn"));
    repaint();
}

void BandPanel::bind (int b)
{
    band = juce::jlimit (0, kNumBands - 1, b);
    for (auto* k : { &freq, &gain, &q, &thr, &range, &attack, &release })
        k->attachment.reset();
    for (auto* c : { &typeBox, &slopeBox, &placeBox })
        c->attachment.reset();
    onAttachment.reset();
    dynAttachment.reset();

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    const auto colour = bandColour (band);
    auto bindKnob = [&] (Knob& k, int param)
    {
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
        k.attachment = std::make_unique<SA> (state, ids::band (band, param), k.slider);
    };
    bindKnob (freq, bpFreq);
    bindKnob (gain, bpGain);
    bindKnob (q, bpQ);
    bindKnob (thr, bpDynThr);
    bindKnob (range, bpDynRange);
    bindKnob (attack, bpDynAttack);
    bindKnob (release, bpDynRelease);
    typeBox.attachment = std::make_unique<CA> (state, ids::band (band, bpType), typeBox.box);
    slopeBox.attachment = std::make_unique<CA> (state, ids::band (band, bpSlope), slopeBox.box);
    placeBox.attachment = std::make_unique<CA> (state, ids::band (band, bpPlace), placeBox.box);
    onButton.setColour (juce::ToggleButton::tickColourId, colour);
    dynButton.setColour (juce::ToggleButton::tickColourId, colour);
    onAttachment = std::make_unique<BA> (state, ids::band (band, bpOn), onButton);
    dynAttachment = std::make_unique<BA> (state, ids::band (band, bpDyn), dynButton);
    repaint();
}

void BandPanel::refreshEnabled (const BandParams& bp)
{
    const bool slopeUsed = bp.type == kLowCut || bp.type == kHighCut || bp.type == kLowShelf || bp.type == kHighShelf;
    const bool dynUsed = typeSupportsDynamics (bp.type);
    gain.slider.setEnabled (typeHasGain (bp.type));
    slopeBox.box.setEnabled (slopeUsed);
    dynButton.setEnabled (dynUsed);
    for (auto* k : { &thr, &range, &attack, &release })
        k->slider.setEnabled (dynUsed && bp.dyn);
}

void BandPanel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (bandColour (band));
    g.fillRoundedRectangle (10.0f, 9.0f, 3.0f, 10.0f, 1.5f);
    g.setColour (textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ((tr ("panel.band") + " " + juce::String (band + 1)).toUpperCase(), 18, 6, 200, 16, juce::Justification::centredLeft, false);
    g.setColour (border);
    g.drawVerticalLine (660, 12.0f, (float) getHeight() - 12.0f);
    g.setColour (textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText (tr ("bp.dynSection").toUpperCase(), 672, 6, 200, 16, juce::Justification::centredLeft, false);
}

void BandPanel::resized()
{
    onButton.setBounds (14, 34, 70, 22);
    auto place = [] (Combo& c, int x, int w)
    {
        c.label.setBounds (x, 24, w, 12);
        c.box.setBounds (x, 37, w, 22);
    };
    place (typeBox, 92, 112);
    place (slopeBox, 212, 98);
    place (placeBox, 318, 92);

    auto knob = [] (Knob& k, int x, int w = 76)
    {
        k.label.setBounds (x, 22, w, 14);
        k.slider.setBounds (x, 36, w, 76);
    };
    knob (freq, 424);
    knob (gain, 506);
    knob (q, 588);
    dynButton.setBounds (676, 54, 90, 22);
    knob (thr, 770);
    knob (range, 852);
    knob (attack, 934);
    knob (release, 1016);
}

// =========================================================================================== editor
ParametricEQEditor::ParametricEQEditor (ParametricEQProcessor& p)
    : OfxEditorBase (p, 1220, 660),
      proc (p),
      header (p.getState(), p.getPresets(), "Parametric EQ", accent),
      display (p),
      strip (p),
      bandPanel (p.getState()),
      outPanel ("panel.output", accent),
      phaseChoice (p.getState(), ids::phaseMode, "c.phase"),
      qualityChoice (p.getState(), ids::linearQuality, "c.quality"),
      abChoice (p.getState(), ids::abState, "c.ab"),
      analyzerChoice (p.getState(), ids::analyzer, "c.analyzer"),
      speedChoice (p.getState(), ids::analyzerSpeed, "c.speed"),
      rangeChoice (p.getState(), ids::analyzerRange, "c.arange"),
      characterChoice (p.getState(), ids::character, "c.character"),
      autoGain (p.getState(), ids::autoGain, "t.autoGain", accent),
      invL (p.getState(), ids::phaseInvL, "t.invL", accent),
      invR (p.getState(), ids::phaseInvR, "t.invR", accent),
      inKnob (p.getState(), ids::inGain, "k.in", accent),
      outKnob (p.getState(), ids::outGain, "k.out", accent),
      scaleKnob (p.getState(), ids::gainScale, "k.scale", accent),
      panKnob (p.getState(), ids::outPan, "k.pan", accent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1220, 40);

    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (phaseChoice, 8, 46, 118, 34);
    place (qualityChoice, 132, 46, 84, 34);
    place (abChoice, 222, 46, 60, 34);
    place (copyButton, 288, 58, 96, 22);
    place (autoGain, 394, 57, 100, 24);
    place (analyzerChoice, 504, 46, 100, 34);
    place (speedChoice, 610, 46, 80, 34);
    place (rangeChoice, 696, 46, 74, 34);
    place (characterChoice, 776, 46, 90, 34);
    place (noteLabel, 872, 46, 340, 34);
    noteLabel.setJustificationType (juce::Justification::centredRight);
    noteLabel.setFont (juce::Font (11.0f));
    noteLabel.setColour (juce::Label::textColourId, textDim);
    noteLabel.setInterceptsMouseClicks (false, false);

    place (display, 8, 88, 944, 344);
    place (outPanel, 960, 88, 252, 344);
    place (inMeter, 968, 114, 46, 206);
    place (outMeter, 1018, 114, 46, 206);
    place (inKnob, 1072, 112, 70, 90);
    place (outKnob, 1144, 112, 70, 90);
    place (scaleKnob, 1072, 208, 70, 90);
    place (panKnob, 1144, 208, 70, 90);
    place (invL, 968, 334, 120, 22);
    place (invR, 1096, 334, 112, 22);

    place (bandPanel, 8, 440, 1204, 118);
    place (strip, 8, 566, 1204, 56);

    copyButton.onClick = [this] { proc.copyActiveToOther(); };

    display.onSelect = [this] (int b) { selectBand (b); };
    strip.onSelect = [this] (int b) { selectBand (b); };
    selectBand (display.getSelected());

    finishSetup();
    display.refresh();
    startTimerHz (30);
}

ParametricEQEditor::~ParametricEQEditor()
{
    stopTimer();
}

void ParametricEQEditor::selectBand (int band)
{
    display.setSelected (band);
    strip.setSelected (band);
    bandPanel.bind (band);
}

void ParametricEQEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    inMeter.setValue (0, level (kMeterInL));
    inMeter.setValue (1, level (kMeterInR));
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
}

void ParametricEQEditor::timerCallback()
{
    refreshFromMeters();
    display.refresh();
    strip.refresh();

    Snapshot s;
    proc.readSnapshot (s);
    bandPanel.refreshEnabled (s.b[display.getSelected()]);

    copyButton.setButtonText (s.g.ab == 0 ? tr ("b.copyAB") : tr ("b.copyBA"));

    juce::String note;
    if (s.g.phaseMode == kLinear)
    {
        const int latency = ParametricEQProcessor::latencyFor (kLinear, s.g.quality, proc.getCurrentSampleRate());
        note = tr ("note.latency") + ": " + juce::String (latency) + " smp ("
               + juce::String (1000.0 * latency / juce::jmax (1.0, proc.getCurrentSampleRate()), 0) + " ms)";
    }
    else
        note = tr ("note.zeroLatency");
    if (s.g.mono)
        note += "   " + tr ("note.mono");
    if (noteLabel.getText() != note)
        noteLabel.setText (note, juce::dontSendNotification);
}
} // namespace ofx::parametriceq
