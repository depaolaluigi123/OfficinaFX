#include "EQMatchEditor.h"

#include <ofx/gui/GraphScale.h>

namespace ofx::eqmatch
{
using namespace gui;
using namespace gui::theme;

namespace
{
    constexpr int kW = 840, kH = 470;
    constexpr float kRangeDb = 36.0f;
    constexpr float kLearnTarget = 30.0f; // seconds shown as a full bar
    const juce::Colour kAccent { 0xff8fbf7a };
    const juce::Colour kSourceColour = copper;
    const juce::Colour kReferenceColour { 0xff6fa8dc };
} // namespace

// =========================================================================================== text block
void TextBlock::setText (const juce::String& t, juce::Colour c, float size)
{
    if (t == text && c == colour && size == fontSize)
        return;
    text = t;
    colour = c;
    fontSize = size;
    repaint();
}

void TextBlock::paint (juce::Graphics& g)
{
    g.setColour (colour);
    g.setFont (juce::Font (fontSize));
    g.drawFittedText (text, getLocalBounds(), juce::Justification::topLeft, 4, 1.0f);
}

// =========================================================================================== learn button
LearnButton::LearnButton (APVTS& state, const char* paramId, const juce::String& key, juce::Colour c)
    : juce::Button (key), captionKey (key), accent (c)
{
    setClickingTogglesState (true);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, *this);
}

void LearnButton::setInfo (bool valid, float seconds) noexcept
{
    const bool changed = valid != haveCurve || std::abs (seconds - learned) > 0.05f;
    haveCurve = valid;
    learned = seconds;
    if (getToggleState())
        blink = (blink + 1) % 30;
    else
        blink = 0;
    if (changed || getToggleState())
        repaint();
}

juce::String LearnButton::formatTime (float seconds)
{
    const int total = (int) seconds;
    if (total < 60)
        return juce::String (total) + " s";
    return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
}

void LearnButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    g.setColour (on ? accent.darker (blink < 15 ? 0.35f : 0.7f) : (highlighted ? panelRaised.brighter (0.1f) : panelRaised));
    g.fillRoundedRectangle (b, 5.0f);
    if (haveCurve)
    {
        // progress: how much has been learned (30 s fills the bar)
        const float w = b.getWidth() * juce::jlimit (0.0f, 1.0f, learned / kLearnTarget);
        g.saveState();
        g.reduceClipRegion (b.toNearestInt());
        g.setColour (accent.withAlpha (0.9f));
        g.fillRect (b.getX(), b.getBottom() - 3.0f, w, 3.0f);
        g.restoreState();
    }
    g.setColour (on ? accent : border);
    g.drawRoundedRectangle (b, 5.0f, 1.0f);

    g.setColour (theme::text);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (tr (captionKey), getLocalBounds().withHeight (21).withTrimmedTop (3), juce::Justification::centred, false);
    g.setColour (on ? theme::text : textDim);
    g.setFont (juce::Font (10.5f));
    g.drawText (haveCurve ? formatTime (learned) : tr ("eqm.empty"), getLocalBounds().withTrimmedTop (19).withTrimmedBottom (4),
                juce::Justification::centred, false);
}

// =========================================================================================== graph
MatchGraph::MatchGraph (EQMatchProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    refresh();
}

void MatchGraph::refresh()
{
    const unsigned v0 = proc.getSlot (kSource).getVersion(), v1 = proc.getSlot (kReference).getVersion();
    Curve before = eq;
    proc.getCorrection (eq);
    bool changed = eq != before;
    if (v0 != lastVersions[0] || v1 != lastVersions[1])
    {
        haveSource = proc.getSlot (kSource).read (source);
        haveReference = proc.getSlot (kReference).read (reference);
        lastVersions[0] = v0;
        lastVersions[1] = v1;
        changed = true;
        auto mean = [] (const Curve& c)
        {
            double s = 0.0;
            for (float v : c)
                s += (double) v;
            return (float) (s / kBands);
        };
        const float ms = mean (source), mr = mean (reference);
        offset = haveSource && haveReference ? 0.5f * (ms + mr) : haveSource ? ms : haveReference ? mr : 0.0f;
    }
    if (changed)
        repaint();
}

juce::Rectangle<float> MatchGraph::graph() const
{
    return getLocalBounds().toFloat().reduced (6.0f, 6.0f).withTrimmedLeft (30.0f).withTrimmedBottom (16.0f);
}

juce::Path MatchGraph::line (const Curve& db, float shift, float limit) const
{
    const auto r = graph();
    juce::Path path;
    for (int b = 0; b < kBands; ++b)
    {
        const float level = juce::jlimit (-limit, limit, db[(size_t) b] - shift);
        const juce::Point<float> p { r.getX() + r.getWidth() * (float) b / (float) (kBands - 1),
                                     juce::jmap (level, -kRangeDb, kRangeDb, r.getBottom(), r.getY()) };
        if (b == 0)
            path.startNewSubPath (p);
        else
            path.lineTo (p);
    }
    return path;
}

void MatchGraph::paint (juce::Graphics& g)
{
    const auto r = graph();
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);

    g.setFont (juce::Font (10.0f));
    for (int db = -24; db <= 24; db += 12)
    {
        const float y = juce::jmap ((float) db, -kRangeDb, kRangeDb, r.getBottom(), r.getY());
        g.setColour (db == 0 ? border.brighter (0.4f) : border);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), juce::Rectangle<float> (2.0f, y - 7.0f, 26.0f, 14.0f), juce::Justification::centredRight, false);
    }
    const LogScale scale { 20.0, 20000.0 };
    for (int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
    {
        const float x = r.getX() + r.getWidth() * scale.toNorm (hz);
        g.setColour (border);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (hz >= 1000 ? juce::String (hz / 1000) + " kHz" : juce::String (hz) + " Hz",
                    juce::Rectangle<float> (50.0f, 14.0f).withCentre ({ x, r.getBottom() + 9.0f }), juce::Justification::centred, false);
    }

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    if (haveReference)
    {
        g.setColour (kReferenceColour);
        g.strokePath (line (reference, offset, kRangeDb), juce::PathStrokeType (1.6f));
    }
    if (haveSource)
    {
        g.setColour (kSourceColour);
        g.strokePath (line (source, offset, kRangeDb), juce::PathStrokeType (1.6f));
    }
    g.setColour (kAccent);
    g.strokePath (line (eq, 0.0f, kRangeDb), juce::PathStrokeType (2.2f));
    g.restoreState();

    float x = r.getX() + 10.0f;
    g.setFont (juce::Font (11.0f));
    for (const auto& [key, colour] : { std::pair<const char*, juce::Colour> { "eqm.curve.source", kSourceColour },
                                       { "eqm.curve.reference", kReferenceColour }, { "eqm.curve.eq", kAccent } })
    {
        const auto label = tr (key);
        const float w = (float) g.getCurrentFont().getStringWidth (label) + 4.0f;
        g.setColour (colour);
        g.fillEllipse (x, r.getY() + 8.0f, 7.0f, 7.0f);
        g.setColour (text);
        g.drawText (label, juce::Rectangle<float> (x + 12.0f, r.getY() + 4.0f, w, 15.0f), juce::Justification::centredLeft, false);
        x += w + 30.0f;
    }
}

// =========================================================================================== editor
EQMatchEditor::EQMatchEditor (EQMatchProcessor& p)
    : OfxEditorBase (p, kW, kH),
      proc (p),
      header (p.getState(), p.getPresets(), "EQ Match", kAccent),
      graph (p),
      learnPanel ("eqm.panel.learn", kAccent),
      shapePanel ("eqm.panel.shape", kAccent),
      rangePanel ("eqm.panel.range", kAccent),
      learnSource (p.getState(), ids::learnSource, "eqm.learnSource", kSourceColour),
      learnReference (p.getState(), ids::learnReference, "eqm.learnReference", kReferenceColour),
      amount (p.getState(), ids::amount, "eqm.amount", kAccent),
      smoothing (p.getState(), ids::smoothing, "eqm.smoothing", kAccent),
      maxGain (p.getState(), ids::maxGain, "eqm.maxGain", kAccent),
      lowFreq (p.getState(), ids::lowFreq, "eqm.low", kAccent),
      highFreq (p.getState(), ids::highFreq, "eqm.high", kAccent),
      outGain (p.getState(), ids::outGain, "eqm.out", kAccent),
      levelMatch (p.getState(), ids::levelMatch, "eqm.levelMatch", kAccent),
      phase (p.getState(), ids::phase, "eqm.phase"),
      meterIn (OfxMeter::Kind::Level, 2, "eqm.meter.in"),
      meterOut (OfxMeter::Kind::Level, 2, "eqm.meter.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, kW, 40);
    place (graph, 8, 48, 744, 202);
    place (meterIn, 760, 48, 34, 202);
    place (meterOut, 798, 48, 34, 202);

    place (learnPanel, 8, 258, 280, 204);
    place (learnSource, 16, 284, 128, 38);
    place (learnReference, 152, 284, 128, 38);
    place (clearSource, 16, 328, 128, 24);
    place (clearReference, 152, 328, 128, 24);
    place (swapButton, 16, 358, 70, 24);
    place (loadButton, 92, 358, 188, 24);
    place (fileLine, 18, 388, 262, 14);
    place (hint, 18, 406, 262, 52);

    place (shapePanel, 296, 258, 270, 204);
    place (amount, 302, 284, 84, 104);
    place (smoothing, 388, 284, 84, 104);
    place (maxGain, 474, 284, 84, 104);
    place (levelMatch, 304, 404, 120, 24);
    place (phase, 432, 396, 126, 44);

    place (rangePanel, 574, 258, 258, 204);
    place (lowFreq, 580, 284, 78, 104);
    place (highFreq, 662, 284, 78, 104);
    place (outGain, 744, 284, 82, 104);

    clearSource.onClick = [this] { proc.clearCurve (kSource); };
    clearReference.onClick = [this] { proc.clearCurve (kReference); };
    swapButton.onClick = [this] { proc.swapCurves(); };
    loadButton.onClick = [this] { chooseFile(); };

    languageChanged();
    finishSetup();
    refresh();
    startTimerHz (30);
}

EQMatchEditor::~EQMatchEditor()
{
    stopTimer();
}

void EQMatchEditor::languageChanged()
{
    clearSource.setButtonText (tr ("eqm.clearSource"));
    clearReference.setButtonText (tr ("eqm.clearReference"));
    swapButton.setButtonText (tr ("eqm.swap"));
    loadButton.setButtonText (tr ("eqm.loadFile"));
}

void EQMatchEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> (tr ("eqm.chooseFile"), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self = juce::Component::SafePointer<EQMatchEditor> (this)] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (self != nullptr && file != juce::File())
                                  self->proc.loadReferenceFile (file);
                          });
}

void EQMatchEditor::refresh()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    graph.refresh();

    const auto& src = proc.getSlot (kSource);
    const auto& ref = proc.getSlot (kReference);
    learnSource.setInfo (src.isValid(), src.getSeconds());
    learnReference.setInfo (ref.isValid(), ref.getSeconds());

    const auto info = proc.getLoadInfo();
    const auto name = proc.getReferenceName();
    juce::String line;
    auto colour = textDim;
    if (info.state == ReferenceLoader::kLoading)
        line = tr ("eqm.loading") + " " + juce::String (juce::roundToInt (info.progress * 100.0f)) + " %";
    else if (info.state == ReferenceLoader::kFailed)
    {
        line = tr (info.error == ReferenceLoader::kNoSignal ? "eqm.err.quiet" : "eqm.err.read");
        colour = meterHigh;
    }
    else if (name.isNotEmpty())
        line = tr ("eqm.file") + name;
    fileLine.setText (line, colour, 11.0f);

    const bool learningSource = proc.isLearning (kSource), learningReference = proc.isLearning (kReference);
    hint.setText (tr (learningSource ? "eqm.hint.source"
                      : learningReference ? "eqm.hint.reference"
                      : ! src.isValid() ? "eqm.hint.noSource"
                      : ! ref.isValid() ? "eqm.hint.noReference" : "eqm.hint.ready"),
                  text, 11.0f);
}
} // namespace ofx::eqmatch
