// Tests of Officina Tuner (see plugins/Tuner/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <TunerIds.h>
#include <TunerNotes.h>
#include <TunerProcessor.h>

#include <chrono>

using namespace ofx::tuner;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = TunerProcessor;
using Reading = TunerProcessor::Reading;

constexpr double kTwoPi = 6.283185307179586;

double hzOf (double midi, double ref = 440.0) { return ref * std::pow (2.0, (midi - 69.0) / 12.0); }

/** Band-limited sum of partials (amplitude a[h-1] for harmonic h) at frequency f0, peak scaled to `peakDb`. */
Signal harmonicTone (double f0, const std::vector<double>& amps, double seconds, double peakDb = -8.0)
{
    const double fs = ofxtest::sampleRate();
    const int n = ofxtest::samples (seconds);
    std::vector<double> x ((size_t) n, 0.0);
    double peak = 1.0e-9;
    for (size_t h = 0; h < amps.size(); ++h)
    {
        if (amps[h] == 0.0 || (double) (h + 1) * f0 > 9000.0)
            continue;
        for (int i = 0; i < n; ++i)
            x[(size_t) i] += amps[h] * std::sin (kTwoPi * (double) (h + 1) * f0 * i / fs + 0.7 * (double) h);
    }
    for (double v : x)
        peak = std::max (peak, std::abs (v));
    const double g = ofxtest::fromDb (peakDb) / peak;
    Signal s ((size_t) n);
    for (int i = 0; i < n; ++i)
        s[(size_t) i] = (float) (x[(size_t) i] * g);
    return s;
}

std::vector<double> sawAmps (int count = 40)
{
    std::vector<double> a ((size_t) count);
    for (int i = 0; i < count; ++i)
        a[(size_t) i] = 1.0 / (i + 1);
    return a;
}

Signal sineTone (double f0, double seconds, double peakDb = -8.0) { return ofxtest::sine (ofxtest::samples (seconds), f0, peakDb); }

Reading feed (Rig<Plugin>& rig, const Signal& s, int block = 480)
{
    rig.run (s, block);
    return rig.proc.getReading();
}

double centsOf (double f, double ref) { return 1200.0 * std::log2 (f / ref); }
} // namespace

// ------------------------------------------------------------------------------------------------ generic checks
OFX_TEST (tuner_fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (tuner_state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (tuner_mono) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (tuner_translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (tuner_bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (tuner_editor) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (tuner_param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (tuner_presets) { ofxtest::checkPresetsProcess<Plugin>(); }

OFX_TEST (tuner_latency_is_zero)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin>();
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

OFX_TEST (tuner_parameters_and_presets)
{
    Rig<Plugin> rig;
    OFX_CHECK_NEAR (rig.get (ids::reference), 440.0f, 1.0e-4);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::tuning), 0.0f) && ofxtest::paramNear (rig.get (ids::transpose), 0.0f) && ofxtest::paramNear (rig.get (ids::mute), 0.0f));
    auto* ref = rig.proc.getState().getParameter (ids::reference);
    OFX_CHECK (ref->getText (ref->convertTo0to1 (442.0f), 32) == "442.0");
    auto& presets = rig.proc.getPresets();
    OFX_CHECK (presets.getNumFactory() == 4);
    const auto names = presets.getAllNames();
    OFX_CHECK (names[0] == "Default" && names[1] == "Guitar" && names[2] == "Bass" && names[3] == "Muted Guitar");
    OFX_CHECK (presets.loadPreset (3));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::tuning), (float) kGuitar) && ofxtest::paramNear (rig.get (ids::mute), 1.0f));
    OFX_CHECK (presets.loadPreset (2));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::tuning), (float) kBass4) && ofxtest::paramNear (rig.get (ids::mute), 0.0f));
}

OFX_TEST (tuner_note_names)
{
    Rig<Plugin> rig; // registers the strings
    auto& t = ofx::core::Translations::get();
    t.setLanguage (ofx::Language::English, false);
    OFX_CHECK (noteName (69, true) == "A4" && noteName (61, true) == "C#4" && noteName (23, true) == "B0" && noteName (60, false) == "C");
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (noteName (69, true) == "La4" && noteName (61, true) == "Do#4" && noteName (67, false) == "Sol" && noteName (71, true) == "Si4");
    t.setLanguage (ofx::Language::English, false);
}

// ------------------------------------------------------------------------------------------------ pitch reading
OFX_TEST (tuner_every_semitone_b0_to_e6)
{
    Rig<Plugin> rig;
    double worst = 0.0;
    int bad = 0;
    for (int pass = 0; pass < 2; ++pass)
        for (int m = 23; m <= 88; ++m)
        {
            // a tuned note, then a mistuned one (+-20 cents); pass 1 uses a sawtooth instead of a sine
            const double detune = pass == 0 ? 0.0 : (double) ((m * 7) % 41 - 20);
            const double f = hzOf (m + detune / 100.0);
            const auto in = pass == 0 ? sineTone (f, 1.0) : harmonicTone (f, sawAmps(), 1.0);
            const auto r = feed (rig, in);
            const double err = std::abs (r.cents - detune);
            worst = std::max (worst, r.active ? err : 99.0);
            if (! r.active || r.midiNote != m || err > 1.0)
            {
                ++bad;
                std::printf ("    midi %d detune %.0f: active %d note %d cents %.3f\n", m, detune, r.active ? 1 : 0, r.midiNote, r.cents);
            }
        }
    std::printf ("    every semitone B0..E6 (sine and saw, detuned): worst error %.4f cents, failures %d\n", worst, bad);
    OFX_CHECK (bad == 0);
}

OFX_TEST (tuner_weak_fundamental)
{
    Rig<Plugin> rig;
    double worst = 0.0;
    for (int m : { 40, 45, 52, 57, 64, 71 })
    {
        const double f = hzOf (m);
        // fundamental 30 dB below the strongest partial
        const auto r = feed (rig, harmonicTone (f, { 0.0316, 1.0, 0.7, 0.5, 0.35, 0.25, 0.18 }, 1.0));
        worst = std::max (worst, std::abs (r.cents));
        OFX_CHECK (r.active && r.midiNote == m);
        OFX_CHECK (std::abs (r.cents) < 1.0);
    }
    std::printf ("    weak fundamental (-30 dB): worst error %.4f cents\n", worst);
}

OFX_TEST (tuner_noise_gives_no_jumps)
{
    Rig<Plugin> rig;
    std::mt19937 rng (11);
    std::uniform_real_distribution<double> uni (-1.0, 1.0);
    double worstJump = 0.0, worstSpread = 0.0;
    for (double f : { 82.41, 220.0, 659.26 })
        for (int kind = 0; kind < 2; ++kind)
        {
            auto s = kind == 0 ? sineTone (f, 3.0) : harmonicTone (f, sawAmps(), 3.0);
            double e2 = 0.0;
            for (float v : s)
                e2 += (double) v * v;
            const double a = std::sqrt (e2 / (double) s.size()) * 0.01 * std::sqrt (3.0); // -40 dB, uniform
            for (auto& v : s)
                v += (float) (a * uni (rng));
            double last = 0.0, lo = 1.0e9, hi = -1.0e9;
            bool first = true;
            const int chunk = ofxtest::samples (0.02);
            for (size_t pos = 0; pos + (size_t) chunk <= s.size(); pos += (size_t) chunk)
            {
                const Signal part (s.begin() + (long) pos, s.begin() + (long) pos + chunk);
                rig.run (part, 480);
                const auto r = rig.proc.getReading();
                if (pos < (size_t) ofxtest::samples (1.0))
                    continue;
                OFX_CHECK (r.active);
                const double c = 100.0 * (hzOf (0) > 0 ? 0.0 : 0.0) + (1200.0 * std::log2 (r.hz / f));
                if (! first)
                    worstJump = std::max (worstJump, std::abs (c - last));
                first = false;
                last = c;
                lo = std::min (lo, c);
                hi = std::max (hi, c);
            }
            worstSpread = std::max (worstSpread, hi - lo);
        }
    std::printf ("    noise -40 dB: worst jump between updates %.4f cents, worst spread %.4f cents\n", worstJump, worstSpread);
    OFX_CHECK (worstJump < 2.0);
    OFX_CHECK (worstSpread < 2.0);
}

OFX_TEST (tuner_silence_holds_one_second_then_blank)
{
    Rig<Plugin> rig;
    OFX_CHECK (! rig.proc.getReading().active);
    auto r = feed (rig, sineTone (220.0, 1.0));
    OFX_CHECK (r.active && r.midiNote == 57);
    r = feed (rig, ofxtest::silence (ofxtest::samples (0.6)));
    OFX_CHECK (r.active && r.midiNote == 57 && std::abs (r.cents) < 1.0); // held
    r = feed (rig, ofxtest::silence (ofxtest::samples (0.4)));
    const bool at1s = r.active; // detector latency + 1 s hold: still on or just off
    r = feed (rig, ofxtest::silence (ofxtest::samples (1.0)));
    OFX_CHECK (! r.active);
    std::printf ("    hold: active 0.6 s after the end, %s at 1.0 s, off at 2.0 s\n", at1s ? "still on" : "off");
    // white noise alone never shows a note
    r = feed (rig, ofxtest::noise (ofxtest::samples (2.0), 0.3f, 4));
    OFX_CHECK (! r.active);
    // a quiet tone below -60 dBFS is ignored
    r = feed (rig, sineTone (220.0, 1.5, -70.0));
    OFX_CHECK (! r.active);
    // and a new note after the blank is found at once
    r = feed (rig, sineTone (330.0, 0.8));
    OFX_CHECK (r.active && r.midiNote == 64);
}

OFX_TEST (tuner_new_note_replaces_old_without_gliding)
{
    Rig<Plugin> rig;
    auto r = feed (rig, sineTone (220.0, 0.8));
    OFX_CHECK (r.midiNote == 57);
    r = feed (rig, sineTone (233.08, 0.8)); // A#3, 100 cents up: more than the 60 cents jump threshold
    OFX_CHECK (r.active && r.midiNote == 58 && std::abs (r.cents) < 1.0);
}

OFX_TEST (tuner_string_choice_for_each_tuning)
{
    Rig<Plugin> rig;
    int checked = 0, bad = 0;
    for (int tuning = kGuitar; tuning < kNumTunings; ++tuning)
        for (int transpose : { 0, 2, -3 })
        {
            rig.set (ids::tuning, (float) tuning);
            rig.set (ids::transpose, (float) transpose);
            const auto& info = getTuning (tuning);
            for (int i = 0; i < info.count; ++i)
                for (double detune : { 8.0, -17.0 })
                {
                    const int midi = info.notes[i] + transpose;
                    if (hzOf (midi + detune / 100.0) < 27.5) // below the detector's lowest frequency (B0 lowered by a minor third)
                        continue;
                    const auto r = feed (rig, harmonicTone (hzOf (midi + detune / 100.0), sawAmps(), 0.9));
                    ++checked;
                    const bool ok = r.active && r.stringIndex == i && r.midiNote == midi && std::abs (r.cents - detune) < 1.0;
                    if (! ok)
                    {
                        ++bad;
                        std::printf ("    tuning %d transpose %d string %d detune %.0f: got string %d note %d cents %.2f active %d\n", tuning,
                                     transpose, i, detune, r.stringIndex, r.midiNote, r.cents, r.active ? 1 : 0);
                    }
                }
        }
    std::printf ("    string choice: %d cases, %d wrong\n", checked, bad);
    OFX_CHECK (bad == 0);

    // chromatic: no string, nearest semitone, transposition ignored
    rig.set (ids::tuning, (float) kChromatic);
    rig.set (ids::transpose, 3.0f);
    const auto r = feed (rig, sineTone (hzOf (50.2), 0.9));
    OFX_CHECK (r.active && r.stringIndex == -1 && r.midiNote == 50 && std::abs (r.cents - 20.0) < 1.0);
    // the far side of the scale: between two strings the nearer one wins and the error is larger than 50 cents
    rig.set (ids::tuning, (float) kGuitar);
    rig.set (ids::transpose, 0.0f);
    const auto r2 = feed (rig, sineTone (hzOf (47.4), 0.9)); // between E2 (40) and A2 (45)? nearer to A2 + 2.4 st
    OFX_CHECK (r2.stringIndex == 1 && std::abs (r2.cents - 240.0) < 1.5);
}

OFX_TEST (tuner_reference_pitch)
{
    Rig<Plugin> rig;
    rig.set (ids::reference, 442.0f);
    auto r = feed (rig, sineTone (440.0, 0.9));
    const double expected = 1200.0 * std::log2 (440.0 / 442.0);
    std::printf ("    reference 442: A4 at 440 Hz reads %.4f cents (expected %.4f)\n", r.cents, expected);
    OFX_CHECK (r.active && r.midiNote == 69);
    OFX_CHECK (std::abs (expected + 7.85) < 0.01);
    OFX_CHECK (std::abs (r.cents - expected) < 0.2);
    for (float ref : { 430.0f, 435.0f, 445.5f, 450.0f })
    {
        rig.set (ids::reference, ref);
        r = feed (rig, sineTone (hzOf (57, ref), 0.9));
        OFX_CHECK (r.active && r.midiNote == 57 && std::abs (r.cents) < 0.3);
    }
}

OFX_TEST (tuner_channels_and_block_sizes)
{
    // left only, right only, opposite phases: all are heard
    {
        Rig<Plugin> rig;
        const auto tone = sineTone (196.0, 0.9);
        const Signal zero = ofxtest::silence ((int) tone.size());
        Signal neg = tone;
        for (auto& v : neg)
            v = -v;
        rig.run (tone, zero, nullptr, nullptr, 480);
        auto r = rig.proc.getReading();
        OFX_CHECK (r.active && r.midiNote == 55 && std::abs (r.cents) < 0.5);
        rig.run (ofxtest::silence (ofxtest::samples (2.0)), 480);
        OFX_CHECK (! rig.proc.getReading().active);
        rig.run (zero, tone, nullptr, nullptr, 480);
        r = rig.proc.getReading();
        OFX_CHECK (r.active && r.midiNote == 55);
        rig.run (ofxtest::silence (ofxtest::samples (2.0)), 480);
        rig.run (tone, neg, nullptr, nullptr, 480);
        r = rig.proc.getReading();
        OFX_CHECK (r.active && r.midiNote == 55 && std::abs (r.cents) < 0.5);
    }
    // the result does not depend on the block size
    const auto tone = harmonicTone (146.83, sawAmps(), 1.3);
    Reading ref;
    bool have = false;
    for (int block : { 1, 33, 480, 4096 })
    {
        Rig<Plugin> rig (false, 4096);
        const auto r = feed (rig, tone, block);
        if (have)
            OFX_CHECK (r.active == ref.active && r.hz == ref.hz && r.cents == ref.cents && r.midiNote == ref.midiNote);
        ref = r;
        have = true;
    }
}

// ------------------------------------------------------------------------------------------------ audio path
OFX_TEST (tuner_audio_is_bit_exact)
{
    Rig<Plugin> rig;
    const int n = ofxtest::samples (1.5);
    Signal l = ofxtest::noise (n, 0.6f, 3), r = ofxtest::noise (n, 0.4f, 8);
    const Signal tone = sineTone (110.0, 1.5, -10.0);
    for (int i = 0; i < n / 2; ++i)
        l[(size_t) i] = tone[(size_t) i], r[(size_t) i] = 0.5f * tone[(size_t) i];
    const auto out = rig.run (l, r, nullptr, nullptr, std::vector<int> { 480, 1, 77, 1024 });
    bool same = ofxtest::nearlyEqual (out.l, l) && ofxtest::nearlyEqual (out.r, r);
    OFX_CHECK (same);
    rig.set (ids::tuning, (float) kBass4);
    rig.set (ids::reference, 432.0f);
    const auto out2 = rig.run (l, r, nullptr, nullptr, 300);
    OFX_CHECK (ofxtest::nearlyEqual (out2.l, l) && ofxtest::nearlyEqual (out2.r, r));
    std::printf ("    audio unchanged: %s\n", same ? "yes" : "NO");
    // values at the extremes survive too
    const Signal big = ofxtest::constant (256, 20.0f);
    const auto out3 = rig.run (big, big);
    OFX_CHECK (ofxtest::nearlyEqual (out3.l, big));
}

OFX_TEST (tuner_mute_fades_in_10_ms)
{
    Rig<Plugin> rig;
    const double fs = ofxtest::sampleRate();
    const Signal dc = ofxtest::constant (ofxtest::samples (0.2), 0.5f);
    rig.run (dc, 480);
    rig.set (ids::mute, 1.0f);
    auto out = rig.run (dc, 480);
    int firstZero = -1;
    double maxStep = 0.0;
    bool monotonic = true;
    for (size_t i = 0; i < out.l.size(); ++i)
    {
        if (firstZero < 0 && out.l[i] == 0.0f)
            firstZero = (int) i;
        if (i > 0)
        {
            maxStep = std::max (maxStep, (double) std::abs (out.l[i] - out.l[i - 1]));
            monotonic = monotonic && out.l[i] <= out.l[i - 1];
        }
    }
    const double fadeMs = 1000.0 * firstZero / fs;
    std::printf ("    mute: silent after %.2f ms, largest step %.5f\n", fadeMs, maxStep);
    OFX_CHECK (firstZero > 0 && fadeMs >= 9.0 && fadeMs <= 10.5);
    OFX_CHECK (monotonic && maxStep < 0.5 / (0.0099 * fs) * 1.05);
    OFX_CHECK (ofxtest::peakLinear (out.l, (size_t) ofxtest::samples (0.02)) <= ofxtest::kSampleTolerance);
    // the tuner keeps listening while muted
    auto r = feed (rig, sineTone (440.0, 0.9));
    OFX_CHECK (r.active && r.midiNote == 69);
    out = rig.run (sineTone (440.0, 0.3), 480);
    OFX_CHECK (ofxtest::peakLinear (out.l) <= ofxtest::kSampleTolerance && ofxtest::peakLinear (out.r) <= ofxtest::kSampleTolerance);
    // and it fades back in
    rig.set (ids::mute, 0.0f);
    out = rig.run (dc, 480);
    OFX_CHECK (out.l.back() == 0.5f && out.l[0] < 0.01f);
}

OFX_TEST (tuner_mono_sums_the_audio)
{
    Rig<Plugin> rig;
    rig.set ("mono", 1.0f);
    const Signal a = ofxtest::noise (2000, 0.5f, 1), b = ofxtest::noise (2000, 0.5f, 2);
    const auto out = rig.run (a, b, nullptr, nullptr, 480);
    bool ok = true;
    for (size_t i = 0; i < a.size(); ++i)
        ok = ok && std::abs (out.l[i] - 0.5f * (a[i] + b[i])) < 1.0e-6f && ofxtest::sampleNear (out.l[i], out.r[i]);
    OFX_CHECK (ok);
}

OFX_TEST (tuner_cost)
{
    if (ofxtest::skipCpuCheck())
        return;
    Rig<Plugin> rig (false, 512);
    const auto s = harmonicTone (110.0, sawAmps(), 10.0);
    const auto t0 = std::chrono::steady_clock::now();
    rig.run (s, 512);
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("    cost: %.1f ms for 10 s of audio (%.2f %% of one core)\n", ms, ms / 100.0);
    OFX_CHECK (ms < 3000.0);
}

/** Writes snapshots of the editor with a note on the screen (only when OFX_SNAPSHOT_DIR is set). */
OFX_TEST (tuner_editor_with_a_note)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig<Plugin> rig;
    rig.set (ids::tuning, (float) kGuitar);
    auto& t = ofx::core::Translations::get();
    for (double detune : { 0.0, -23.0 })
    {
        const auto r = feed (rig, harmonicTone (hzOf (59 + detune / 100.0), sawAmps(), 0.9));
        OFX_CHECK (r.active && r.stringIndex == 4);
        for (auto language : { ofx::Language::English, ofx::Language::Italian })
        {
            t.setLanguage (language, false);
            const auto image = ofxtest::renderEditor (rig);
            OFX_CHECK (image.isValid());
            if (dir.isNotEmpty() && image.isValid())
            {
                const auto file = juce::File (dir).getChildFile (juce::String ("Tuner_note") + (detune == 0.0 ? "A" : "B") + (language == ofx::Language::Italian ? "_it.png" : "_en.png"));
                file.deleteFile();
                juce::FileOutputStream stream (file);
                if (stream.openedOk())
                    juce::PNGImageFormat().writeImageToStream (image, stream);
            }
        }
    }
    t.setLanguage (ofx::Language::English, false);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::tuner::TunerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::tuner::TunerProcessor>(); }
