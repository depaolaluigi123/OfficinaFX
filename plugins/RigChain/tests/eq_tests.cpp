// OfficinaFX Rig Chain - tests of the guitar and bass equalisers with sliders. GPLv3.
#include <ofx/test/ProcessorTests.h>

#include <PedalBox.h>
#include <RigChainEditor.h>
#include <RigChainProcessor.h>

#include <ofx/dsp/EqKit.h>

#include <chrono>
#include <complex>
#include <random>

using namespace ofx::rigchain;
using ofxtest::Signal;
using Rig = ofxtest::Rig<RigChainProcessor>;
namespace kit = ofx::eqkit;

namespace
{
using Knobs = std::array<float, kMaxKnobs>;

double fs() { return ofxtest::sampleRate(); }

Knobs defaults (int type) { return PedalData::ofType (type).k; }

void setBands (Knobs& k, int count) { k[eq::kCount] = (float) (count - 3) / 7.0f; }
void setRange (Knobs& k, int which, int db) { k[(size_t) which] = (float) (db / 6 - 1) / 7.0f; }
void setGain (Knobs& k, int band, double db) { k[(size_t) (eq::kGain + band)] = eq::gainPosition (db); }
void setFreq (Knobs& k, int type, int band, double hz)
{
    k[(size_t) (eq::kFreq + band)] = knobPosition (pedalInfo (type).knobs[eq::kFreq + band], (float) hz);
}

Signal run (int type, const Knobs& k, const Signal& in)
{
    auto pedal = createPedal (type);
    pedal->prepare (fs(), 128);
    Signal l = in, r = in;
    for (size_t i = 0; i < in.size(); i += 128)
    {
        const int n = (int) std::min<size_t> (128, in.size() - i);
        pedal->setKnobs (k.data(), {});
        pedal->process (l.data() + i, r.data() + i, n);
    }
    OFX_CHECK (l == r);
    return l;
}

/** The impulse response; its transform at any frequency is the response of the pedal. */
struct Response
{
    Signal h;
    Response (int type, const Knobs& k)
    {
        Signal in ((size_t) ofxtest::samples (1.0), 0.0f);
        in[0] = 0.01f; // small: far below the soft limit
        h = run (type, k, in);
    }
    double db (double hz) const
    {
        std::complex<double> sum {};
        const auto step = std::polar (1.0, -2.0 * ofxtest::kTestPi * hz / fs());
        std::complex<double> z { 1.0, 0.0 };
        for (float v : h)
        {
            sum += (double) v * z;
            z *= step;
        }
        return 20.0 * std::log10 (std::max (1.0e-12, std::abs (sum) / 0.01));
    }
};

/** What the analogue bells of these settings give together. */
double formula (const eq::Settings& s, double hz)
{
    double total = s.level;
    for (int b = 0; b < s.bands; ++b)
        if (s.gain[b] != 0.0)
            total += kit::analogMagnitudeDb ({ kit::Kind::Bell, s.hz[b], s.gain[b], eq::bandQ (s.hz, s.bands, b) }, hz);
    return total;
}
} // namespace

OFX_TEST (slider_eq_default_frequencies_and_values)
{
    const std::vector<std::vector<double>> guitar {
        { 200, 800, 3200 }, { 100, 400, 1600, 6400 }, { 100, 250, 800, 2000, 6400 }, { 100, 200, 400, 800, 1600, 3200 },
        { 100, 200, 400, 800, 1600, 3200, 6400 }, { 60, 100, 200, 400, 800, 1600, 3200, 6400 },
        { 60, 120, 200, 400, 800, 1600, 3200, 6400, 12800 }, { 30, 60, 120, 200, 400, 800, 1600, 3200, 6400, 12800 } };
    const std::vector<std::vector<double>> bass {
        { 60, 500, 4500 }, { 50, 400, 800, 4500 }, { 50, 120, 400, 800, 4500 }, { 50, 120, 400, 500, 800, 4500 },
        { 50, 120, 400, 500, 800, 4500, 10000 }, { 30, 50, 120, 400, 500, 800, 4500, 10000 },
        { 30, 50, 120, 250, 400, 500, 800, 4500, 10000 }, { 30, 50, 120, 250, 400, 500, 800, 2000, 4500, 10000 } };
    for (int type : { (int) GuitarEq, (int) BassEq })
    {
        const bool low = type == BassEq;
        auto k = defaults (type);
        auto s = eq::read (low, k.data());
        OFX_CHECK (s.bands == 7 && s.range == 12.0 && s.levelRange == 12.0 && s.level == 0.0 && pedalWidth (type) == 2);
        for (int n = 3; n <= 10; ++n)
        {
            setBands (k, n);
            s = eq::read (low, k.data());
            const auto& wanted = (low ? bass : guitar)[(size_t) (n - 3)];
            OFX_CHECK (s.bands == n && (int) wanted.size() == n);
            for (int b = 0; b < n; ++b)
                OFX_CHECK_NEAR (s.hz[b], wanted[(size_t) b], 1.0e-9);
        }
        for (int b = 0; b < eq::kBands; ++b)
            OFX_CHECK (knobText (pedalInfo (type).knobs[eq::kFreq + b], k[(size_t) (eq::kFreq + b)]) == "Auto"
                       && s.gain[b] == 0.0);
        setFreq (k, type, 2, 777.0);
        OFX_CHECK_NEAR (eq::read (low, k.data()).hz[2], 777.0, 0.1);
    }
}

OFX_TEST (slider_eq_flat_is_bit_exact)
{
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    Signal in (8000);
    for (auto& v : in)
        v = u (rng);
    for (int type : { (int) GuitarEq, (int) BassEq })
    {
        auto k = defaults (type);
        OFX_CHECK (run (type, k, in) == in);
        setBands (k, 10);
        setRange (k, eq::kRange, 48);
        OFX_CHECK (run (type, k, in) == in);
        // back to flat after a boost: exact again once the glide has ended
        auto pedal = createPedal (type);
        pedal->prepare (fs(), 128);
        auto boosted = k;
        setGain (boosted, 3, 20.0);
        setGain (boosted, eq::kLevel - eq::kGain, -6.0);
        Signal l = ofxtest::noise (ofxtest::samples (1.0), 0.2f, 5), r = l;
        const Signal original = l;
        for (size_t i = 0; i + 128 <= l.size(); i += 128)
        {
            pedal->setKnobs ((i < l.size() / 4 ? boosted : k).data(), {});
            pedal->process (l.data() + i, r.data() + i, 128);
        }
        bool same = true;
        for (size_t i = l.size() * 3 / 4; i + 128 <= l.size(); ++i)
            same = same && l[i] == original[i];
        OFX_CHECK (same);
    }
}

OFX_TEST (slider_eq_response_follows_the_formula)
{
    for (int type : { (int) GuitarEq, (int) BassEq })
        for (int n : { 3, 7, 10 })
        {
            auto k = defaults (type);
            setBands (k, n);
            setRange (k, eq::kRange, 18);
            for (int b = 0; b < n; ++b)
                setGain (k, b, b % 3 == 0 ? 9.0 : b % 3 == 1 ? -12.0 : 5.0);
            setGain (k, eq::kLevel, -3.0);
            const auto s = eq::read (type == BassEq, k.data());
            const Response r (type, k);
            double worst = 0.0;
            for (double hz = 25.0; hz < 16000.0; hz *= 1.12)
                worst = std::max (worst, std::abs (r.db (hz) - formula (s, hz)));
            std::printf ("    %s, %2d bands: within %.2f dB of the analogue bells, 25 Hz .. 16 kHz\n", pedalInfo (type).name, n, worst);
            OFX_CHECK (worst < 0.8);
        }
    // one band alone reaches its gain at its frequency
    for (double db : { 12.0, -12.0 })
    {
        auto k = defaults (GuitarEq);
        setGain (k, 3, db);
        OFX_CHECK_NEAR (Response (GuitarEq, k).db (800.0), db, 0.2);
    }
}

OFX_TEST (slider_eq_neighbours_join_smoothly)
{
    for (int type : { (int) GuitarEq, (int) BassEq })
        for (int n = 3; n <= 10; ++n)
        {
            auto k = defaults (type);
            setBands (k, n);
            for (int b = 0; b < n; ++b)
                setGain (k, b, 6.0);
            const auto s = eq::read (type == BassEq, k.data());
            double lo = 100.0, hi = -100.0, widest = 0.0, narrowest = 100.0;
            for (double hz = s.hz[0]; hz <= s.hz[n - 1]; hz *= 1.03)
            {
                const double db = formula (s, hz);
                lo = std::min (lo, db);
                hi = std::max (hi, db);
            }
            for (int b = 1; b < n; ++b)
            {
                widest = std::max (widest, std::log2 (s.hz[b] / s.hz[b - 1]));
                narrowest = std::min (narrowest, std::log2 (s.hz[b] / s.hz[b - 1]));
            }
            const bool regular = widest < 1.01 && narrowest > 0.99; // an octave apart everywhere (6 and 7 guitar bands)
            std::printf ("    %s, %2d bands all at +6: %.1f .. %.1f dB between the outer ones%s\n", pedalInfo (type).name, n, lo, hi,
                         regular ? " (regular set)" : "");
            if (regular)
                OFX_CHECK (hi - lo < 2.5);
        }
}

OFX_TEST (slider_eq_ranges_are_separate_and_output_stays_safe)
{
    auto k = defaults (GuitarEq);
    setGain (k, 3, 48.0);
    setGain (k, eq::kLevel, -48.0);
    for (int range : { 6, 12, 48 })
        for (int levelRange : { 6, 24, 48 })
        {
            setRange (k, eq::kRange, range);
            setRange (k, eq::kLevelRange, levelRange);
            const auto s = eq::read (false, k.data());
            OFX_CHECK (s.gain[3] == (double) range && s.level == -(double) levelRange);
        }
    setRange (k, eq::kRange, 12);
    setRange (k, eq::kLevelRange, 6);
    OFX_CHECK_NEAR (Response (GuitarEq, k).db (800.0), 12.0 - 6.0, 0.3);

    for (int type : { (int) GuitarEq, (int) BassEq })
    {
        auto loud = defaults (type);
        setBands (loud, 10);
        setRange (loud, eq::kRange, 48);
        setRange (loud, eq::kLevelRange, 48);
        for (int b = 0; b <= eq::kLevel; b += (b == 9 ? 11 : 1))
            setGain (loud, b, 48.0);
        const auto out = run (type, loud, ofxtest::noise (ofxtest::samples (1.0), 1.0f, 7));
        float peak = 0.0f;
        bool finite = true;
        for (float v : out)
        {
            finite = finite && std::isfinite (v);
            peak = std::max (peak, std::abs (v));
        }
        std::printf ("    %s with everything at +48: peak %.1f\n", pedalInfo (type).name, peak);
        OFX_CHECK (finite && peak <= 24.0f);
    }
}

OFX_TEST (slider_eq_changes_do_not_click)
{
    auto pedal = createPedal (BassEq);
    pedal->prepare (fs(), 128);
    Signal l = ofxtest::sine (ofxtest::samples (3.0), 200.0, -20.0), r = l;
    std::mt19937 rng (5);
    auto k = defaults (BassEq);
    for (size_t i = 0; i + 128 <= l.size(); i += 128)
    {
        if (i % (128 * 40) == 0)
        {
            setBands (k, 3 + (int) (rng() % 8));
            for (int b = 0; b < 10; ++b)
                setGain (k, b, (double) (rng() % 25) - 12.0);
        }
        pedal->setKnobs (k.data(), {});
        pedal->process (l.data() + i, r.data() + i, 128);
    }
    double step = 0.0, peak = 0.0;
    for (size_t i = 1; i + 128 <= l.size(); ++i)
    {
        step = std::max (step, (double) std::abs (l[i] - l[i - 1]));
        peak = std::max (peak, (double) std::abs (l[i]));
    }
    const double relative = step / (peak * 2.0 * ofxtest::kTestPi * 200.0 / fs());
    std::printf ("    random bands and gains: largest step %.2f times that of a sine of the same peak\n", relative);
    OFX_CHECK (relative < 1.3);
}

OFX_TEST (slider_eq_band_count_keeps_the_curve)
{
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, GuitarEq));
    OFX_CHECK (rig.proc.getUsedPlaces (0) == 2);
    auto set = [&] (int k, float v) { rig.proc.setKnob (0, k, v); };
    set (eq::kGain + 0, eq::gainPosition (-6.0));
    set (eq::kGain + 3, eq::gainPosition (6.0)); // 800 Hz
    set (eq::kFreq + 3, knobPosition (pedalInfo (GuitarEq).knobs[eq::kFreq + 3], 900.0f));
    rig.proc.setEqBands (0, 10);
    auto d = rig.proc.getPedal (0);
    const auto s = eq::read (false, d.k.data());
    OFX_CHECK (s.bands == 10);
    for (int b = 0; b < 10; ++b)
        OFX_CHECK (d.k[(size_t) (eq::kFreq + b)] == 0.0f);
    OFX_CHECK_NEAR (s.gain[0], -6.0, 0.05); // below the lowest old band: its gain
    OFX_CHECK (s.gain[5] > 4.5 && s.gain[5] <= 6.0); // 800 Hz, next to the old band at 900
    OFX_CHECK (s.gain[9] == 0.0);
    rig.proc.setEqBands (0, 3);
    OFX_CHECK (eq::read (false, rig.proc.getPedal (0).k.data()).bands == 3 && rig.proc.getPedal (0).k[eq::kGain + 5] == 0.5f);

    // the state keeps everything
    set (eq::kFreq + 1, 0.4f);
    set (eq::kRange, 1.0f);
    juce::MemoryBlock state;
    rig.proc.getStateInformation (state);
    Rig other;
    other.proc.setStateInformation (state.getData(), (int) state.getSize());
    const auto a = rig.proc.getPedal (0), b = other.proc.getPedal (0);
    OFX_CHECK (b.type == GuitarEq);
    for (int i = 0; i < kMaxKnobs; ++i)
        OFX_CHECK_NEAR (a.k[(size_t) i], b.k[(size_t) i], 1.0e-6);
}

OFX_TEST (slider_eq_cpu)
{
    if (fs() != 44100.0 || ofxtest::skipCpuCheck())
        return;
    for (double rate : { 48000.0, 96000.0 })
        for (const bool moving : { false, true })
        {
            auto k = defaults (GuitarEq);
            setBands (k, 10);
            for (int b = 0; b < 10; ++b)
                setGain (k, b, b % 2 == 0 ? 6.0 : -6.0);
            const auto in = ofxtest::noise ((int) rate, 0.1f, 2);
            double load = 1.0e9;
            for (int pass = 0; pass < 3; ++pass)
            {
                auto pedal = createPedal (GuitarEq);
                pedal->prepare (rate, 128);
                auto l = in, r = in;
                auto changed = k;
                const auto start = std::chrono::steady_clock::now();
                for (size_t i = 0; i + 128 <= l.size(); i += 128)
                {
                    if (moving) // one slider dragged all the time
                        setGain (changed, 4, 6.0 * std::sin ((double) i / rate * 3.0));
                    pedal->setKnobs (changed.data(), {});
                    pedal->process (l.data() + i, r.data() + i, 128);
                }
                load = std::min (load, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
            }
            std::printf ("    cpu at %.0f kHz, 10 bands, %s: %.2f %% of real time\n", rate / 1000.0,
                         moving ? "one slider moving" : "still", 100.0 * load);
            OFX_CHECK (load < (rate < 50000.0 ? 0.12 : 0.24));
        }
}

OFX_TEST (slider_eq_editor_and_pictures)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, GuitarEq) && rig.proc.insertPedal (1, BassEq) && rig.proc.insertPedal (2, GuitarEq));
    OFX_CHECK (rig.proc.insertPedal (kPlaces, BassEq) && rig.proc.insertPedal (kPlaces + 1, GuitarEq));
    rig.proc.setEqBands (0, 10);
    rig.proc.setEqBands (1, 7);
    rig.proc.setEqBands (2, 3);
    rig.proc.setEqBands (kPlaces, 10);
    for (int position : { 0, 1, 2, kPlaces })
        for (int b = 0; b < 10; ++b)
            rig.proc.setKnob (position, eq::kGain + b, eq::gainPosition (9.0 * std::sin (b * 1.1 + position)));
    rig.proc.setKnob (kPlaces, eq::kFreq + 3, knobPosition (pedalInfo (BassEq).knobs[eq::kFreq], 310.0f));

    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    editor.refresh();
    auto* panel = editor.getBox (0).getEqPanel();
    OFX_CHECK (panel != nullptr && panel->isVisible() && panel->getNumBands() == 10);
    if (panel == nullptr)
        return;
    // the travel of a slider is the chosen range; the level has its own
    OFX_CHECK (panel->getSlider (0).getMaximum() == 12.0 && panel->getLevelSlider().getMaximum() == 12.0);
    rig.proc.setKnob (0, eq::kRange, 1.0f);
    rig.proc.setKnob (0, eq::kLevelRange, 0.0f);
    editor.refresh();
    OFX_CHECK (panel->getSlider (0).getMaximum() == 48.0 && panel->getLevelSlider().getMaximum() == 6.0);
    panel->getSlider (4).setValue (30.0, juce::sendNotificationSync);
    OFX_CHECK_NEAR (eq::gainDb (rig.proc.getPedal (0).k[eq::kGain + 4]), 30.0, 1.0e-3);
    rig.proc.setKnob (0, eq::kRange, 1.0f / 7.0f); // back to 12: shown limited, the stored value kept
    editor.refresh();
    OFX_CHECK (panel->getSlider (4).getValue() == 12.0);
    OFX_CHECK_NEAR (eq::gainDb (rig.proc.getPedal (0).k[eq::kGain + 4]), 30.0, 1.0e-3);
    rig.proc.setKnob (0, eq::kRange, 1.0f / 7.0f);
    rig.proc.setKnob (0, eq::kLevelRange, 1.0f / 7.0f);
    rig.proc.setKnob (0, eq::kGain + 4, eq::gainPosition (4.5));
    // typed values
    panel->getField (2).applyText ("1,5k");
    OFX_CHECK_NEAR (eq::read (false, rig.proc.getPedal (0).k.data()).hz[2], 1500.0, 1.0);
    panel->getField (2).applyText ("auto");
    OFX_CHECK (rig.proc.getPedal (0).k[eq::kFreq + 2] == 0.0f && panel->getField (2).getText() == "120");
    static_cast<ofx::gui::ValueSlider&> (panel->getSlider (1)).applyText ("-3,5");
    OFX_CHECK_NEAR (eq::gainDb (rig.proc.getPedal (0).k[eq::kGain + 1]), -3.5, 1.0e-3);

    for (const bool italian : { false, true })
    {
        ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        for (int percent : { 100, 75 })
        {
            editor.setSize (1120 * percent / 100, 720 * percent / 100);
            editor.refresh();
            const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
            OFX_CHECK (image.getWidth() == 1120 * percent / 100);
            if (dir.isEmpty())
                continue;
            const auto file = juce::File (dir).getChildFile ("rig_eq_" + juce::String (italian ? "it_" : "en_") + juce::String (percent) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

/** The pedals with a transistor or tube button and the two buttons more of the synth. */
OFX_TEST (choice_buttons_editor_and_pictures)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, TrebleBooster) && rig.proc.insertPedal (1, TransistorFuzz)
               && rig.proc.insertPedal (2, TubeDrive) && rig.proc.insertPedal (3, GuitarSynth));
    OFX_CHECK (rig.proc.insertPedal (kPlaces, GuitarSynth) && rig.proc.insertPedal (kPlaces + 1, SustainFuzz));
    rig.proc.setKnob (0, 3, 1.0f);
    rig.proc.setKnob (1, 4, 0.2f);
    rig.proc.setKnob (kPlaces, 19, 1.0f);
    rig.proc.setKnob (kPlaces, 20, 1.0f);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    for (const bool italian : { false, true })
    {
        ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        for (int percent : { 100, 75 })
        {
            editor.setSize (1120 * percent / 100, 720 * percent / 100);
            editor.refresh();
            const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
            OFX_CHECK (image.getWidth() == 1120 * percent / 100);
            if (dir.isEmpty())
                continue;
            const auto file = juce::File (dir).getChildFile ("rig_types_" + juce::String (italian ? "it_" : "en_") + juce::String (percent) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

/** The Octaver with its Mode button: Mono and Poly side by side, both languages, two sizes. */
OFX_TEST (octaver_pedal_pictures)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, Octaver) && rig.proc.insertPedal (1, Octaver));
    rig.proc.setKnob (1, 4, 0.5f);
    rig.proc.setKnob (1, 5, 0.3f);
    rig.proc.setKnob (1, 0, 1.0f);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    for (const bool italian : { false, true })
    {
        ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        for (int percent : { 100, 75 })
        {
            editor.setSize (1120 * percent / 100, 720 * percent / 100);
            editor.refresh();
            const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
            OFX_CHECK (image.getWidth() == 1120 * percent / 100);
            if (dir.isEmpty())
                continue;
            const auto file = juce::File (dir).getChildFile ("rig_octaver_" + juce::String (italian ? "it_" : "en_") + juce::String (percent) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

/** No pedal name is cut off: every type in both languages, at 75 and 100 %. */
OFX_TEST (pedal_titles_fit_their_box)
{
    Rig rig;
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    int shortened = 0;
    for (const bool italian : { false, true })
    {
        ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        for (int type = 1; type < kNumPedalTypes; ++type)
        {
            rig.proc.removePedal (0);
            OFX_CHECK (rig.proc.insertPedal (0, type));
            for (int percent : { 75, 100 })
            {
                editor.setSize (1120 * percent / 100, 720 * percent / 100);
                editor.refresh();
                const auto t = editor.getBox (0).title();
                const float width = t.font.getStringWidthFloat (t.text) * PedalBox::kTitleSqueeze;
                const bool fits = width <= (float) t.area.getWidth() && t.font.getHeight() >= 9.5f;
                if (! fits || (t.shortened && percent == 100))
                    std::printf ("    %s %d %%: \"%s\" %.0f of %d px, size %.1f%s\n", italian ? "IT" : "EN", percent, t.text.toRawUTF8(), width,
                                 t.area.getWidth(), t.font.getHeight(), t.shortened ? " (short form)" : "");
                shortened += t.shortened && percent == 100 ? 1 : 0;
                OFX_CHECK (fits);
            }
        }
    }
    std::printf ("    short forms used: %d\n", shortened);
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

namespace
{
juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> at, juce::Point<float> down, int flags = juce::ModifierKeys::leftButtonModifier,
                          int clicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (flags), 0.5f, 0.0f, 0.0f, 0.0f, 0.0f,
             &c, &c, now, down, now, clicks, at != down };
}

/** A left click in the middle of a control, which must be what the editor shows there. */
void click (juce::AudioProcessorEditor& editor, juce::Component& target)
{
    const auto centre = target.getLocalBounds().getCentre();
    OFX_CHECK (editor.getComponentAt (editor.getLocalPoint (&target, centre)) == &target);
    target.mouseDown (mouseAt (target, centre.toFloat(), centre.toFloat()));
    target.mouseUp (mouseAt (target, centre.toFloat(), centre.toFloat()));
}

/** The texts of the items of a menu, as a screen reader gets them. */
void menuTexts (juce::Component& c, juce::StringArray& into)
{
    if (auto handler = c.createAccessibilityHandler())
        if (handler->getTitle().isNotEmpty())
            into.add (handler->getTitle());
    for (auto* child : c.getChildren())
        menuTexts (*child, into);
}

/** Clicks the button that shows `shown`, returns the texts of its menu and picks the entry `pick`
    (from 0) with the keys. */
juce::StringArray clickMenu (juce::AudioProcessorEditor& editor, juce::Component& box, const juce::String& shown, int pick)
{
    juce::TextButton* button = nullptr;
    for (auto* c : box.getChildren())
        if (auto* b = dynamic_cast<juce::TextButton*> (c))
            if (b->isVisible() && b->getButtonText() == shown)
                button = b;
    juce::StringArray texts;
    OFX_CHECK (button != nullptr);
    if (button == nullptr)
    {
        std::printf ("    no button \"%s\"\n", shown.toRawUTF8());
        return texts;
    }
    const auto before = editor.getChildren();
    click (editor, *button);
    juce::Component* menu = nullptr;
    for (auto* c : editor.getChildren())
        if (! before.contains (c))
            menu = c;
    OFX_CHECK (menu != nullptr);
    if (menu == nullptr)
        return texts;
    OFX_CHECK (editor.getLocalBounds().contains (menu->getBounds()));
    menuTexts (*menu, texts);
    for (int i = 0; i <= pick; ++i)
        menu->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
    menu->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
    // the choice arrives with the next message: delivered here (the base of the manager is private)
    ((juce::AsyncUpdater*) juce::ModalComponentManager::getInstance())->handleUpdateNowIfNeeded();
    if (editor.getIndexOfChildComponent (menu) >= 0)
        editor.removeChildComponent (menu);
    return texts;
}
} // namespace

OFX_TEST (new_buttons_and_sliders_by_mouse)
{
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, TrebleBooster) && rig.proc.insertPedal (1, TransistorFuzz)
               && rig.proc.insertPedal (2, TubeDrive) && rig.proc.insertPedal (3, GuitarSynth) && rig.proc.insertPedal (4, GuitarEq));
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    editor.setVisible (true); // not on the screen: there is no window
    editor.setSize (1120, 720);
    editor.refresh();
    const auto step = [&] (int position, int knob)
    { return stepIndex (pedalInfo (rig.proc.getPedal (position).type).knobs[knob], rig.proc.getPedal (position).k[(size_t) knob]); };
    const auto show = [] (const char* what, const juce::StringArray& t) { std::printf ("    %s: %s\n", what, t.joinIntoString (" | ").toRawUTF8()); };

    for (const bool italian : { false, true })
    {
        ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        for (int position : { 0, 1, 2 })
            rig.proc.setKnob (position, position == 0 ? 3 : position == 1 ? 4 : 5, 0.0f);
        rig.proc.setKnob (3, 19, 0.0f);
        rig.proc.setKnob (3, 20, 0.0f);
        rig.proc.setEqBands (4, 7);
        rig.proc.setKnob (4, eq::kRange, 1.0f / 7.0f);
        rig.proc.setKnob (4, eq::kLevelRange, 1.0f / 7.0f);
        editor.refresh();
        const juce::String si (italian ? "Silicio" : "Silicon"), ge (italian ? "Germanio" : "Germanium");

        auto texts = clickMenu (editor, editor.getBox (0), "Standard", 3);
        show ("Type (treble)", texts);
        OFX_CHECK (texts.contains ("OC44 (" + ge + ")") && texts.contains ("BC108 (" + si + ")") && texts.contains ("MOSFET (" + si + ")"));
        OFX_CHECK (step (0, 3) == 3);
        texts = clickMenu (editor, editor.getBox (1), "AC128", 4);
        show ("Type (fuzz)", texts);
        OFX_CHECK (texts.contains ("AC128 (" + ge + ")") && texts.contains ("2N3904 (" + si + ")"));
        OFX_CHECK (step (1, 4) == 4);
        texts = clickMenu (editor, editor.getBox (2), "12AX7", 5);
        show ("Tube", texts);
        OFX_CHECK (texts.contains ("12AU7") && texts.contains ("6SN7"));
        OFX_CHECK (step (2, 5) == 5);
        texts = clickMenu (editor, editor.getBox (3), "Mono", 1);
        show ("Mode", texts);
        OFX_CHECK (step (3, 19) == 1);
        texts = clickMenu (editor, editor.getBox (3), italian ? "Chitarra" : "Guitar", 1);
        show ("Input", texts);
        OFX_CHECK (step (3, 20) == 1);

        auto& box = editor.getBox (4);
        texts = clickMenu (editor, box, ofx::tr ("rig.eq.bands").replace ("%1", "7"), 7);
        show ("bands", texts);
        OFX_CHECK (eq::read (false, rig.proc.getPedal (4).k.data()).bands == 10);
        const auto pm = juce::String::charToString (0xb1);
        texts = clickMenu (editor, box, ofx::tr ("rig.eq.range") + " " + pm + "12 dB", 3);
        show ("band range", texts);
        OFX_CHECK (eq::read (false, rig.proc.getPedal (4).k.data()).range == 24.0);
        texts = clickMenu (editor, box, ofx::tr ("rig.eq.levelRange") + " " + pm + "12 dB", 0);
        show ("level range", texts);
        OFX_CHECK (eq::read (false, rig.proc.getPedal (4).k.data()).levelRange == 6.0);
        editor.refresh();

        auto* panel = box.getEqPanel();
        auto& field = panel->getField (2);
        auto c = field.getLocalBounds().getCentre().toFloat();
        OFX_CHECK (editor.getComponentAt (editor.getLocalPoint (&field, c.toInt())) == &field);
        field.mouseDown (mouseAt (field, c, c, juce::ModifierKeys::rightButtonModifier));
        field.mouseUp (mouseAt (field, c, c, juce::ModifierKeys::rightButtonModifier));
        auto* typing = field.getEntry().getEditor();
        OFX_CHECK (typing != nullptr);
        if (typing != nullptr)
        {
            typing->setText ("1,5k", false);
            if (typing->onReturnKey)
                typing->onReturnKey();
        }
        OFX_CHECK_NEAR (eq::read (false, rig.proc.getPedal (4).k.data()).hz[2], 1500.0, 1.0);
        field.mouseDown (mouseAt (field, c, c));
        field.mouseDrag (mouseAt (field, c.translated (0.0f, -30.0f), c));
        field.mouseUp (mouseAt (field, c.translated (0.0f, -30.0f), c));
        const double dragged = eq::read (false, rig.proc.getPedal (4).k.data()).hz[2];
        OFX_CHECK (dragged > 1600.0);
        field.mouseDown (mouseAt (field, c, c, juce::ModifierKeys::leftButtonModifier, 2));
        field.mouseDoubleClick (mouseAt (field, c, c, juce::ModifierKeys::leftButtonModifier, 2));
        field.mouseUp (mouseAt (field, c, c, juce::ModifierKeys::leftButtonModifier, 2));
        OFX_CHECK (rig.proc.getPedal (4).k[eq::kFreq + 2] == 0.0f);

        auto& slider = panel->getSlider (2);
        c = slider.getLocalBounds().getCentre().toFloat();
        OFX_CHECK (editor.getComponentAt (editor.getLocalPoint (&slider, c.toInt())) == &slider);
        const auto up = c.withY (8.0f);
        slider.mouseDown (mouseAt (slider, c, c));
        slider.mouseDrag (mouseAt (slider, up, c));
        slider.mouseUp (mouseAt (slider, up, c));
        const double gain = eq::gainDb (rig.proc.getPedal (4).k[eq::kGain + 2]);
        std::printf ("    typed 1,5k, dragged to %.0f Hz; slider dragged to %+.1f dB\n", dragged, gain);
        OFX_CHECK (gain > 6.0);
        slider.mouseDown (mouseAt (slider, c, c, juce::ModifierKeys::leftButtonModifier, 2));
        slider.mouseDoubleClick (mouseAt (slider, c, c, juce::ModifierKeys::leftButtonModifier, 2));
        slider.mouseUp (mouseAt (slider, c, c, juce::ModifierKeys::leftButtonModifier, 2));
        OFX_CHECK_NEAR (eq::gainDb (rig.proc.getPedal (4).k[eq::kGain + 2]), 0.0, 0.05);
    }
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}
