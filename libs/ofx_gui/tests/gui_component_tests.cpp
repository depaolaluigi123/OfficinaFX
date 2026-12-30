// Tests of the shared GUI components (headless: logic helpers plus snapshot rendering).
#include <ofx/core/OfxProcessor.h>
#include <ofx/core/Translations.h>
#include <ofx/gui/BandStrip.h>
#include <ofx/gui/EqCurveView.h>
#include <ofx/gui/FilePicker.h>
#include <ofx/gui/GainReductionMeter.h>
#include <ofx/gui/LoudnessDisplay.h>
#include <ofx/gui/Logo.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxLookAndFeel.h>
#include <ofx/gui/SpectrumView.h>
#include <ofx/gui/StepSequencerView.h>
#include <ofx/gui/StereoMeters.h>
#include <ofx/gui/TabBar.h>
#include <ofx/gui/UiKit.h>
#include <ofx/gui/ValueEntry.h>
#include <ofx/gui/XYPad.h>
#include <ofx/test/OfxTest.h>

using namespace ofx::gui;

namespace
{
/** Smallest possible processor, to give the components a value tree. */
class DummyProcessor : public ofx::core::OfxProcessor
{
public:
    DummyProcessor() : OfxProcessor (makeBuses(), "GuiTestDummy", makeLayout()) {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    ofx::core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double, int) override {}
    void processDsp (juce::AudioBuffer<float>&) override {}

private:
    static BusesProperties makeBuses()
    {
        return BusesProperties()
            .withInput ("Input", juce::AudioChannelSet::stereo(), true)
            .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    }
    static APVTS::ParameterLayout makeLayout()
    {
        APVTS::ParameterLayout layout;
        layout.add (ofx::core::makeFloat ("x", "X", ofx::core::linearRange (0.0f, 10.0f), 5.0f));
        layout.add (ofx::core::makeFloat ("y", "Y", ofx::core::linearRange (-12.0f, 12.0f), 0.0f, "dB"));
        layout.add (ofx::core::makeBool ("solo1", "Solo 1", false));
        layout.add (ofx::core::makeBool ("mute1", "Mute 1", false));
        layout.add (ofx::core::makeBool ("byp1", "Bypass 1", false));
        return layout;
    }

    ofx::core::PresetManager presets { apvts, "GuiTestDummy", {} };
};

/** Renders a component and reports how many distinct pixels it painted. */
int paintedPixels (juce::Component& c, int w, int h)
{
    c.setBounds (0, 0, w, h);
    const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    if (! image.isValid())
        return 0;
    int distinct = 0;
    const auto first = image.getPixelAt (0, 0);
    for (int y = 0; y < image.getHeight(); y += 3)
        for (int x = 0; x < image.getWidth(); x += 3)
            distinct += image.getPixelAt (x, y) != first ? 1 : 0;
    return distinct;
}
} // namespace

OFX_TEST (graph_scales_round_trip)
{
    LogScale f;
    OFX_CHECK_NEAR (f.toNorm (20.0), 0.0, 1e-9);
    OFX_CHECK_NEAR (f.toNorm (20000.0), 1.0, 1e-9);
    OFX_CHECK_NEAR (f.toNorm (632.455532), 0.5, 1e-6);
    OFX_CHECK_NEAR (f.fromNorm (f.toNorm (1234.0)), 1234.0, 1e-2);
    LinearScale d { -24.0, 24.0 };
    OFX_CHECK_NEAR (d.toNorm (0.0), 0.5, 1e-12);
    OFX_CHECK_NEAR (d.fromNorm (0.75), 12.0, 1e-12);
}

OFX_TEST (static_helpers)
{
    // XY pad: top-left of the area is (0, 1), bottom-right is (1, 0), clamped outside
    const juce::Rectangle<float> area (10.0f, 20.0f, 100.0f, 50.0f);
    auto p = XYPad::valuesFromPosition ({ 10.0f, 20.0f }, area);
    OFX_CHECK (p.x == 0.0f && p.y == 1.0f);
    p = XYPad::valuesFromPosition ({ 110.0f, 70.0f }, area);
    OFX_CHECK (p.x == 1.0f && p.y == 0.0f);
    p = XYPad::valuesFromPosition ({ 500.0f, -50.0f }, area);
    OFX_CHECK (p.x == 1.0f && p.y == 1.0f);

    OFX_CHECK (StepSequencerView::stepAtX (0.0f, 320.0f, 32) == 0);
    OFX_CHECK (StepSequencerView::stepAtX (319.0f, 320.0f, 32) == 31);
    OFX_CHECK (StepSequencerView::stepAtX (-5.0f, 320.0f, 16) == 0);
    OFX_CHECK (StepSequencerView::stepAtX (999.0f, 320.0f, 16) == 15);
    OFX_CHECK (StepSequencerView::stepAtX (170.0f, 320.0f, 16) == 8);
    OFX_CHECK (StepSequencerView::valueAtY (0.0f, 100.0f) == 1.0f && StepSequencerView::valueAtY (100.0f, 100.0f) == 0.0f);

    OFX_CHECK (TabBar::tabAtX (10.0f, 300.0f, 3) == 0 && TabBar::tabAtX (150.0f, 300.0f, 3) == 1);
    OFX_CHECK (TabBar::tabAtX (299.0f, 300.0f, 3) == 2 && TabBar::tabAtX (300.0f, 300.0f, 3) == -1);

    OFX_CHECK_NEAR (GainReductionMeter::fraction (12.0f, 24.0f), 0.5f, 1e-6);
    OFX_CHECK (GainReductionMeter::fraction (-3.0f, 24.0f) == 0.0f && GainReductionMeter::fraction (99.0f, 24.0f) == 1.0f);

    const juce::Rectangle<float> box (0.0f, 0.0f, 200.0f, 200.0f);
    const auto mono = Goniometer::sampleToPoint (0.5f, 0.5f, box);
    OFX_CHECK_NEAR (mono.x, 100.0, 1e-4);
    OFX_CHECK (mono.y < 100.0f);                                  // mono goes straight up
    const auto left = Goniometer::sampleToPoint (0.5f, 0.0f, box);
    OFX_CHECK (left.x < 100.0f && left.y < 100.0f);               // left-only: up and to the left
    const auto out = Goniometer::sampleToPoint (0.5f, -0.5f, box);
    OFX_CHECK_NEAR (out.y, 100.0, 1e-4);                          // out of phase: pure side

    OFX_CHECK (LoudnessDisplay::formatValue (-23.44) == "-23.4");
    OFX_CHECK (LoudnessDisplay::formatValue (-120.0) == "-inf");
    OFX_CHECK (FilePicker::isAudioFile (juce::File ("C:/x/y/Room.WAV")) && ! FilePicker::isAudioFile (juce::File ("a.txt")));
}

OFX_TEST (every_component_renders_in_both_languages)
{
    DummyProcessor proc;
    auto& t = ofx::core::Translations::get();
    OfxLookAndFeel laf;

    SpectrumView spectrum;
    std::vector<float> db (1025);
    for (size_t i = 0; i < db.size(); ++i)
        db[i] = -20.0f - 60.0f * (float) i / (float) db.size();
    spectrum.setSpectrum (SpectrumView::Post, db.data(), (int) db.size(), 48000.0);
    spectrum.setSpectrum (SpectrumView::Pre, db.data(), (int) db.size(), 48000.0);
    spectrum.setSpectrum (SpectrumView::PeakHold, db.data(), (int) db.size(), 48000.0);

    EqCurveView eq;
    eq.setBands ({ EqBand {}, EqBand { ofx::dsp::BiquadType::LowShelf, 100.0f, 4.0f, 0.7f } });
    XYPad pad;
    pad.setAxisKeys ("choice.Left", "choice.Right");
    StepSequencerView steps;
    for (int i = 0; i < 16; ++i)
        steps.setStepValue (i, (float) i / 16.0f);
    Goniometer gonio;
    std::vector<float> l (400), r (400);
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = 0.7f * std::sin (0.1f * (float) i), r[i] = 0.5f * std::sin (0.1f * (float) i + 0.5f);
    gonio.pushSamples (l.data(), r.data(), 400);
    gonio.refresh();
    CorrelationMeter corr;
    corr.setValue (0.8f);
    LoudnessDisplay loud;
    loud.setValues ({ -23.0, -22.0, -24.0, 6.5, -1.5 });
    GainReductionMeter grV (GainReductionMeter::Orientation::Vertical, theme::copper, "gui.reduction");
    GainReductionMeter grH (GainReductionMeter::Orientation::Horizontal, theme::sage, "gui.reduction");
    grV.setReduction (9.0f);
    grH.setReduction (6.0f);
    TabBar tabs ({ "gui.solo", "gui.mute", "gui.range" });
    BandStrip strip (proc.getState(), 1, theme::copper, "solo1", "mute1", "byp1");
    FilePicker picker;

    juce::Component* all[] = { &spectrum, &eq, &pad, &steps, &gonio, &corr, &loud, &grV, &grH, &tabs, &strip, &picker };
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        for (auto* c : all)
        {
            c->setLookAndFeel (&laf);
            OFX_CHECK (paintedPixels (*c, c == &grV ? 40 : 240, c == &grH ? 28 : 160) > 20);
            c->setLookAndFeel (nullptr);
        }
    }
    t.setLanguage (ofx::Language::English, false);
}

OFX_TEST (eq_curve_response_and_dragging)
{
    EqCurveView eq;
    eq.setBounds (0, 0, 600, 300);
    eq.setSampleRate (48000.0);
    eq.setDbRange (-18.0f, 18.0f);

    EqBand peak;
    peak.type = ofx::dsp::BiquadType::Peak;
    peak.frequency = 1000.0f;
    peak.gainDb = 9.0f;
    peak.q = 1.0f;
    EqBand cut;
    cut.type = ofx::dsp::BiquadType::HighPass;
    cut.frequency = 100.0f;
    cut.q = 0.7071f;
    eq.setBands ({ peak, cut });

    OFX_CHECK_NEAR (EqCurveView::bandResponseDb (peak, 48000.0, 1000.0), 9.0, 0.05);
    OFX_CHECK_NEAR (EqCurveView::bandResponseDb (cut, 48000.0, 100.0), -3.01, 0.1);
    OFX_CHECK_NEAR (eq.totalResponseDb (1000.0), 9.0 + EqCurveView::bandResponseDb (cut, 48000.0, 1000.0), 1e-9);
    cut.slopeStages = 2;
    OFX_CHECK_NEAR (EqCurveView::bandResponseDb (cut, 48000.0, 100.0), -6.02, 0.2);
    peak.enabled = false;
    eq.setBands ({ peak, cut });
    OFX_CHECK (eq.totalResponseDb (1000.0) < 0.1);
    peak.enabled = true;
    eq.setBands ({ peak, cut });

    // nodes sit where frequency/gain say; hit testing and dragging move the band
    const auto pos = eq.getNodePosition (0);
    OFX_CHECK (eq.hitTestBand (pos) == 0);
    OFX_CHECK (eq.hitTestBand (pos + juce::Point<float> (50.0f, 50.0f)) == -1);
    int changedBand = -1;
    EqBand last;
    eq.onBandChanged = [&] (int i, const EqBand& b) { changedBand = i; last = b; };
    const auto target = juce::Point<float> (pos.x + 80.0f, pos.y - 40.0f);
    eq.dragBandTo (0, target);
    OFX_CHECK (changedBand == 0);
    OFX_CHECK (last.frequency > 1000.0f && last.gainDb > 9.0f);
    OFX_CHECK_NEAR (eq.getNodePosition (0).x, target.x, 1.0);
    OFX_CHECK_NEAR (eq.getNodePosition (0).y, target.y, 1.0);

    // a cut filter has no gain: vertical drags change nothing
    const float cutGain = eq.getBands()[1].gainDb;
    eq.dragBandTo (1, eq.getNodePosition (1) + juce::Point<float> (0.0f, -60.0f));
    OFX_CHECK (eq.getBands()[1].gainDb == cutGain);

    // dragging outside the view clamps the frequency and the gain
    eq.dragBandTo (0, { 99999.0f, -99999.0f });
    OFX_CHECK (eq.getBands()[0].frequency <= 0.49f * 48000.0f && eq.getBands()[0].gainDb >= -18.0f);
}

OFX_TEST (spectrum_view_mapping)
{
    SpectrumView v;
    v.setBounds (0, 0, 500, 250);
    v.setDbRange (-90.0f, 6.0f);
    OFX_CHECK_NEAR (v.xToFrequency (v.frequencyToX (1000.0)), 1000.0, 0.01);
    OFX_CHECK (v.frequencyToX (20.0) < v.frequencyToX (200.0) && v.frequencyToX (200.0) < v.frequencyToX (2000.0));
    OFX_CHECK_NEAR (v.yToDb (v.dbToY (-30.0f)), -30.0f, 1e-3);
    OFX_CHECK (v.dbToY (0.0f) < v.dbToY (-60.0f));
    OFX_CHECK (v.buildPath (SpectrumView::Post, false).isEmpty());
    std::vector<float> db (513, -40.0f);
    v.setSpectrum (SpectrumView::Post, db.data(), 513, 44100.0);
    OFX_CHECK (! v.buildPath (SpectrumView::Post, true).isEmpty());
    v.clearLayer (SpectrumView::Post);
    OFX_CHECK (v.buildPath (SpectrumView::Post, true).isEmpty());
}

OFX_TEST (parameter_bound_components)
{
    DummyProcessor proc;
    auto& st = proc.getState();

    XYPad pad;
    pad.setBounds (0, 0, 200, 200);
    pad.attach (st, "x", "y");
    OFX_CHECK_NEAR (pad.getX(), 0.5f, 1e-5);   // x default 5 of 0..10
    OFX_CHECK_NEAR (pad.getY(), 0.5f, 1e-5);   // y default 0 of -12..12
    st.getParameter ("x")->setValueNotifyingHost (0.25f);
    st.getParameter ("y")->setValueNotifyingHost (1.0f);
    OFX_CHECK_NEAR (pad.getX(), 0.25f, 1e-5);
    OFX_CHECK_NEAR (pad.getY(), 1.0f, 1e-5);

    float cx = -1.0f, cy = -1.0f;
    XYPad free;
    free.onChange = [&] (float x, float y) { cx = x; cy = y; };
    free.setValues (0.3f, 2.0f, true);
    OFX_CHECK_NEAR (cx, 0.3f, 1e-6);
    OFX_CHECK_NEAR (cy, 1.0f, 1e-6); // clamped

    BandStrip strip (st, 1, theme::copper, "solo1", "", "byp1");
    strip.setBounds (0, 0, 120, 300);
    const auto content = strip.getContentArea();
    OFX_CHECK (content.getHeight() > 150 && content.getY() >= 22);
    BandStrip bare (st, 2, theme::copper, "", "", "");
    bare.setBounds (0, 0, 120, 300);
    OFX_CHECK (bare.getContentArea().getHeight() > strip.getContentArea().getHeight());
}

OFX_TEST (step_sequencer_tab_and_picker_callbacks)
{
    StepSequencerView steps;
    steps.setBounds (0, 0, 400, 100);
    int notified = -1;
    float value = -1.0f;
    steps.onStepChanged = [&] (int s, float v) { notified = s; value = v; };
    steps.setNumSteps (64);
    OFX_CHECK (steps.getNumSteps() == StepSequencerView::kMaxSteps);
    steps.setStepValue (5, 0.75f, true);
    OFX_CHECK (notified == 5 && value == 0.75f && steps.getStepValue (5) == 0.75f);
    steps.setStepValue (5, 7.0f);
    OFX_CHECK (steps.getStepValue (5) == 1.0f);

    TabBar tabs ({ "gui.solo", "gui.mute" });
    int page = -1;
    tabs.onChange = [&] (int p) { page = p; };
    tabs.setSelected (1, true);
    OFX_CHECK (page == 1 && tabs.getSelected() == 1);
    tabs.setSelected (9, true); // clamped to the last tab, already selected: no callback
    OFX_CHECK (tabs.getSelected() == 1);

    FilePicker picker;
    juce::File chosen;
    picker.onFileChosen = [&] (const juce::File& f) { chosen = f; };
    picker.setFile (juce::File ("C:/ir/room.wav"), true);
    OFX_CHECK (chosen.getFileName() == "room.wav" && picker.getDisplayText() == "room.wav");
    OFX_CHECK (FilePicker().getDisplayText() == ofx::tr ("gui.noFile"));
}

namespace
{
juce::MouseEvent press (juce::Component& c, juce::Point<float> pos, int modifiers)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys (modifiers),
             0.5f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, { 30.0f, 30.0f }, now, 1, false };
}

/** Right click, drag, then type: the same behaviour is expected from every control. */
template <class Control>
void checkTypedValue (Control& c, juce::RangedAudioParameter& p)
{
    auto real = [&p] { return (double) p.convertFrom0to1 (p.getValue()); };
    const double before = real();

    c.mouseDown (press (c, { 30.0f, 30.0f }, juce::ModifierKeys::rightButtonModifier));
    OFX_CHECK (c.getEntry().isOpen());
    c.mouseDrag (press (c, { 30.0f, 5.0f }, juce::ModifierKeys::rightButtonModifier));
    c.mouseUp (press (c, { 30.0f, 5.0f }, juce::ModifierKeys::rightButtonModifier));
    OFX_CHECK (c.getEntry().isOpen());
    OFX_CHECK_NEAR (real(), before, 1.0e-6); // a right drag does not turn the knob

    c.getEntry().getEditor()->setText ("3,5 dB", false);
    c.getEntry().getEditor()->onReturnKey();
    OFX_CHECK (! c.getEntry().isOpen());
    OFX_CHECK_NEAR (real(), 3.5, 1.0e-3);

    c.openEntry();
    c.getEntry().getEditor()->setText ("7", false);
    c.getEntry().getEditor()->onEscapeKey();
    OFX_CHECK (! c.getEntry().isOpen());
    OFX_CHECK_NEAR (real(), 3.5, 1.0e-3);

    c.applyText ("abc");
    OFX_CHECK_NEAR (real(), 3.5, 1.0e-3);
    c.applyText ("");
    OFX_CHECK_NEAR (real(), 3.5, 1.0e-3);
    c.applyText ("-6.5");
    OFX_CHECK_NEAR (real(), -6.5, 1.0e-3);
    c.applyText ("999");
    OFX_CHECK_NEAR (real(), 12.0, 1.0e-3);
}
} // namespace

OFX_TEST (right_click_types_the_value)
{
    DummyProcessor p;
    auto& param = *p.getState().getParameter ("y");
    juce::Component parent;
    parent.setBounds (0, 0, 100, 100);
    {
        ValueSlider s;
        parent.addAndMakeVisible (s);
        s.setBounds (0, 0, 60, 80);
        juce::AudioProcessorValueTreeState::SliderAttachment a (p.getState(), "y", s);
        checkTypedValue (s, param);
    }
    param.setValueNotifyingHost (param.getDefaultValue());
    {
        // horizontal slider with the value at its right: the field covers the value, not the track
        ValueSlider s;
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
        parent.setBounds (0, 0, 400, 100);
        parent.addAndMakeVisible (s);
        s.setBounds (0, 0, 300, 40);
        juce::AudioProcessorValueTreeState::SliderAttachment a (p.getState(), "y", s);
        checkTypedValue (s, param);
        s.openEntry();
        OFX_CHECK (s.getEntry().getEditor()->getX() >= 230);
        s.getEntry().getEditor()->onEscapeKey();
        parent.setBounds (0, 0, 100, 100);
    }
    param.setValueNotifyingHost (param.getDefaultValue());
    {
        ofx::uikit::DialKnob d (p.getState(), "y", "k", juce::Colours::orange);
        parent.addAndMakeVisible (d);
        d.setBounds (0, 0, 60, 80);
        checkTypedValue (d, param);
    }
}

OFX_TEST (header_controls_fit_every_editor_width)
{
    DummyProcessor p;
    ofx::core::PresetManager presets (p.getState(), "GuiTestDummy", { { "Default", {} } });
    for (const char* name : { "Tuner", "Analog Feel Master", "Remote Cutoff Tube Compressor" })
    {
        OfxHeaderBar header (p.getState(), presets, name, theme::copper);
        // Long names shrink onto two lines: the controls only have to stay right of the "OFFICINAFX" label.
        const int title = juce::Font (11.0f, juce::Font::bold).getStringWidth ("OFFICINAFX") + 14;
        for (int width = 420; width <= 1000; width += 10)
        {
            header.setBounds (0, 0, width, 40);
            int visible = 0;
            for (int i = 0; i < header.getNumChildComponents(); ++i)
            {
                auto* a = header.getChildComponent (i);
                if (! a->isVisible())
                    continue;
                ++visible;
                OFX_CHECK (a->getWidth() >= 16 && a->getX() >= title && a->getRight() <= width);
                for (int j = i + 1; j < header.getNumChildComponents(); ++j)
                {
                    auto* b = header.getChildComponent (j);
                    OFX_CHECK (! b->isVisible() || ! a->getBounds().intersects (b->getBounds()));
                }
            }
            if (width >= 600)
                OFX_CHECK (visible == 7); // arrows, preset box, Save, Mono, Bypass, Menu
        }
    }
}

OFX_TEST (logo_parses_and_renders)
{
    auto logo = createLogoDrawable();
    OFX_CHECK (logo != nullptr);
    if (logo != nullptr)
        OFX_CHECK (! logo->getBounds().isEmpty());
    OFX_CHECK (renderLogoImage (64).getPixelAt (32, 32).getAlpha() > 0);
}

OFX_TEST (file_picker_extensions_and_clear)
{
    ofx::gui::FilePicker picker;
    picker.setBounds (0, 0, 300, 24);
    picker.setExtensions ({ "nam" });
    picker.setClearable (true);
    int chosen = 0, cleared = 0;
    picker.onFileChosen = [&] (const juce::File&) { ++chosen; };
    picker.onFileCleared = [&] { ++cleared; };

    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory);
    const auto model = folder.getChildFile ("a.NAM"), wrong = folder.getChildFile ("a.wav");
    OFX_CHECK (picker.accepts (model) && ! picker.accepts (wrong));
    OFX_CHECK (picker.getClearArea().isEmpty());

    picker.offerFile (wrong);
    OFX_CHECK (chosen == 0 && picker.getFile() == juce::File());
    OFX_CHECK (picker.getDisplayText() == ofx::tr ("gui.fileUnsupported"));

    picker.offerFile (model);
    OFX_CHECK (chosen == 1 && picker.getFile() == model && picker.getTooltip() == model.getFullPathName());
    OFX_CHECK (! picker.getClearArea().isEmpty());
    picker.setProblem (ofx::gui::FilePicker::Problem::Missing);
    OFX_CHECK (picker.getDisplayText().contains (ofx::tr ("gui.fileMissing")));

    picker.clearFile();
    OFX_CHECK (cleared == 1 && picker.getFile() == juce::File() && picker.getDisplayText() == ofx::tr ("gui.noFile"));
}
