// Tests of Officina Analogizer (see plugins/Analogizer/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/LoudnessMeter.h>
#include <ofx/test/ProcessorTests.h>

#include <AnalogizerIds.h>
#include <AnalogizerProcessor.h>

using namespace ofx::analogizer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = AnalogizerProcessor;

/** Pink noise (economy filter of white noise) scaled to the given RMS level in dBFS. */
Signal pinkNoise (int n, double rmsDb, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> d (-1.0, 1.0);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    Signal s ((size_t) n);
    for (auto& v : s)
    {
        const double w = d (rng);
        b0 = 0.99886 * b0 + w * 0.0555179;
        b1 = 0.99332 * b1 + w * 0.0750759;
        b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856;
        b4 = 0.55000 * b4 + w * 0.5329522;
        b5 = -0.7616 * b5 - w * 0.0168980;
        v = (float) (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362);
        b6 = w * 0.115926;
    }
    const double scale = ofxtest::fromDb (rmsDb) / std::max (1.0e-9, ofxtest::rmsLinear (s));
    for (auto& v : s)
        v = (float) (v * scale);
    return s;
}

double integratedLufs (const Signal& l, const Signal& r, size_t from)
{
    ofx::dsp::LoudnessMeter meter;
    meter.prepare (ofxtest::sampleRate());
    meter.process (l.data() + from, r.data() + from, (int) (l.size() - from));
    return meter.getIntegrated();
}

/** Amplitude of harmonic `k` of `f0` in the last `cycles` whole cycles (coherent correlation). */
double harmonicAmp (const Signal& s, double f0, int k, int cycles)
{
    const double fs = ofxtest::sampleRate();
    const size_t len = (size_t) std::llround (cycles * fs / f0);
    const size_t start = s.size() - len;
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * f0 * k * (double) i / fs;
        re += s[start + i] * std::cos (ph);
        im += s[start + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

Signal drumBurst (int n, double peakDb)
{
    Signal s ((size_t) n, 0.0f);
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    const double fs = ofxtest::sampleRate();
    const int start = ofxtest::samples (0.1);
    for (int i = start; i < n; ++i)
    {
        const double t = (double) (i - start) / fs;
        const double env = std::exp (-t / 0.012);
        s[(size_t) i] = (float) (env * (0.7 * std::sin (2.0 * ofxtest::kTestPi * 180.0 * t) + 0.3 * d (rng)));
    }
    const double scale = ofxtest::fromDb (peakDb) / std::max (1.0e-9, ofxtest::peakLinear (s));
    for (auto& v : s)
        v = (float) (v * scale);
    return s;
}

/** Result of `intensity` percent applied to a 1 kHz sine at -12 dBFS. */
struct Thd
{
    double thd = 0.0, a2 = 0.0, a3 = 0.0; ///< percent of the fundamental
};

Thd measureThd (double intensity)
{
    Rig<Plugin> rig;
    rig.set (ids::intensity, (float) intensity);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -12.0));
    const double a1 = harmonicAmp (out.l, 1000.0, 1, 400);
    const double a2 = harmonicAmp (out.l, 1000.0, 2, 400);
    const double a3 = harmonicAmp (out.l, 1000.0, 3, 400);
    double rest = 0.0;
    for (int k = 4; k <= 8; ++k)
        rest += std::pow (harmonicAmp (out.l, 1000.0, k, 400), 2.0);
    Thd t;
    t.thd = std::sqrt (a2 * a2 + a3 * a3 + rest) / a1 * 100.0;
    t.a2 = a2 / a1 * 100.0;
    t.a3 = a3 / a1 * 100.0;
    return t;
}

double loudnessChange (double intensity)
{
    const int n = ofxtest::samples (12.0);
    const auto inL = pinkNoise (n, -18.0, 1), inR = pinkNoise (n, -18.0, 2);
    Rig<Plugin> rig;
    rig.set (ids::intensity, (float) intensity);
    const auto out = rig.run (inL, inR, nullptr, nullptr, 512);
    const size_t skip = (size_t) ofxtest::samples (1.0);
    return integratedLufs (out.l, out.r, skip) - integratedLufs (inL, inR, skip);
}

double burstReduction (double intensity)
{
    Rig<Plugin> rig;
    rig.set (ids::intensity, (float) intensity);
    const auto in = drumBurst (ofxtest::samples (0.5), -3.0);
    const auto out = rig.run (in);
    return ofxtest::peakDb (in) - ofxtest::peakDb (out.l);
}

/** Level of a 1 kHz sine at -55 dBFS (RMS, last 0.3 s) at `intensity`, in dB. */
double lowLevelDb (double intensity)
{
    Rig<Plugin> rig;
    rig.set (ids::intensity, (float) intensity);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.0), 1000.0, -55.0));
    return ofxtest::rmsDb (out.l, out.l.size() - (size_t) ofxtest::samples (0.3));
}

double maxStepFrom (const Signal& s, size_t from)
{
    double m = 0.0;
    for (size_t i = from + 1; i < s.size(); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}
} // namespace

OFX_TEST (off_is_null)
{
    Rig<Plugin> rig;
    rig.set (ids::active, 0.0f);
    const int latency = rig.proc.getLatencySamples();
    const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.5f, 11);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = (size_t) ofxtest::samples (0.1); i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (intensity_zero_is_transparent)
{
    Rig<Plugin> rig;
    rig.set (ids::intensity, 0.0f);
    auto& m = rig.proc.getMeters();
    m.take (kMeterLedL);
    m.take (kMeterLedR);
    const int latency = rig.proc.getLatencySamples();
    const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.5f, 12);
    const auto out = rig.run (in, in, nullptr, nullptr, 333);
    double maxDiff = 0.0, maxIn = 0.0;
    for (size_t i = (size_t) latency; i < in.size(); ++i)
    {
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
        maxIn = std::max (maxIn, (double) std::abs (in[i - (size_t) latency]));
    }
    OFX_CHECK (maxDiff < 1.0e-4 * maxIn);
    OFX_CHECK (m.take (kMeterLedL) < kLedThresholdDb && m.take (kMeterLedR) < kLedThresholdDb);
}

OFX_TEST (loudness_is_preserved_on_pink_noise)
{
    for (double pc : { 15.0, 50.0, 100.0 })
    {
        const double change = loudnessChange (pc);
        std::printf ("    loudness change on pink noise at %.0f %%: %.3f LU\n", pc, change);
        OFX_CHECK_NEAR (change, 0.0, 0.5);
    }
}

OFX_TEST (low_order_colour_second_harmonic_dominates)
{
    const double pcs[] = { 15.0, 50.0, 100.0 };
    const double targets[] = { 0.3, 1.0, 3.0 };
    for (int k = 0; k < 3; ++k)
    {
        const auto t = measureThd (pcs[k]);
        std::printf ("    THD at %.0f %%: %.3f %% (2nd %.3f %%, 3rd %.3f %%)\n", pcs[k], t.thd, t.a2, t.a3);
        OFX_CHECK (t.thd > targets[k] * 0.75 && t.thd < targets[k] * 1.25);
        OFX_CHECK (t.a2 > 2.0 * t.a3);
    }
}

OFX_TEST (colour_grows_with_intensity)
{
    double previous = -1.0;
    for (double pc : { 0.0, 15.0, 30.0, 50.0, 75.0, 100.0 })
    {
        const double thd = measureThd (pc).thd;
        std::printf ("    THD at %.0f %%: %.3f %%\n", pc, thd);
        OFX_CHECK (thd > previous);
        previous = thd;
    }
}

OFX_TEST (drum_burst_peak_is_reduced)
{
    const double r15 = burstReduction (15.0), r50 = burstReduction (50.0), r100 = burstReduction (100.0);
    std::printf ("    burst peak reduction: %.2f dB at 15 %%, %.2f dB at 50 %%, %.2f dB at 100 %%\n", r15, r50, r100);
    OFX_CHECK (r100 > r15);
    OFX_CHECK (r50 >= 1.0 && r50 <= 4.5);
}

OFX_TEST (low_level_detail_is_lifted)
{
    // below -40 dBFS the density stage adds its full amount (the tone skirts and the trim add a little at 1 kHz)
    const double base = lowLevelDb (0.0);
    const double pcs[] = { 15.0, 50.0, 100.0 };
    const double targets[] = { 0.8, 2.0, 3.5 };
    for (int k = 0; k < 3; ++k)
    {
        const double lift = lowLevelDb (pcs[k]) - base;
        std::printf ("    low-level lift at %.0f %%: %.2f dB\n", pcs[k], lift);
        OFX_CHECK_NEAR (lift, targets[k], 0.5);
    }
}

OFX_TEST (tone_is_tilted_gently)
{
    Rig<Plugin> rig; // intensity 50 %
    auto level = [&] (double hz)
    {
        const auto in = ofxtest::sine (ofxtest::samples (1.0), hz, -20.0);
        const auto out = rig.run (in);
        return ofxtest::rmsDb (out.l, out.l.size() - (size_t) ofxtest::samples (0.2)) - ofxtest::rmsDb (in, in.size() - (size_t) ofxtest::samples (0.2));
    };
    const double mid = level (1000.0);
    const double bell = level (100.0) - mid, presence = level (6500.0) - mid, top = level (18000.0) - mid;
    std::printf ("    bell %.3f dB, presence %.3f dB, top %.3f dB\n", bell, presence, top);
    OFX_CHECK (bell > 0.3 && bell < 1.3);
    OFX_CHECK (presence > 0.3 && presence < 1.3);
    OFX_CHECK (top < -0.6 && top > -2.2);
}

OFX_TEST (intensity_jumps_do_not_click)
{
    const int n = ofxtest::samples (0.9), seg = n / 3;
    const auto in = ofxtest::sine (n, 200.0, -12.0);
    const double natural = maxStepFrom (in, 0);
    Rig<Plugin> rig;
    auto part = [&] (int a, int b) { return Signal (in.begin() + a, in.begin() + b); };
    rig.set (ids::intensity, 0.0f);
    const auto o1 = rig.run (part (0, seg));
    rig.set (ids::intensity, 100.0f);
    const auto o2 = rig.run (part (seg, 2 * seg));
    rig.set (ids::intensity, 0.0f);
    const auto o3 = rig.run (part (2 * seg, n));
    const auto out = ofxtest::concat ({ o1.l, o2.l, o3.l });
    OFX_CHECK (maxStepFrom (out, (size_t) ofxtest::samples (0.1)) < natural * 1.4 + 0.002);
}

OFX_TEST (output_does_not_depend_on_block_size)
{
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.3f, 21);
    Rig<Plugin> a, b;
    a.set (ids::intensity, 40.0f);
    b.set (ids::intensity, 40.0f);
    const auto outA = a.run (in, in, nullptr, nullptr, 64);
    const auto outB = b.run (in, in, nullptr, nullptr, 512);
    const double nullAt = ofxtest::nullDb (outA.l, outB.l);
    std::printf ("    block 64 vs 512: %.1f dB\n", nullAt);
    OFX_CHECK (nullAt < -100.0);
}

OFX_TEST (moving_intensity_is_continuous_across_block_sizes)
{
    // while the intensity moves the amounts refresh in chunks: the output must stay finite and smooth for odd block sizes
    const int n = ofxtest::samples (0.5);
    const auto in = ofxtest::sine (n, 300.0, -9.0);
    Rig<Plugin> rig;
    rig.set (ids::intensity, 0.0f);
    rig.run (ofxtest::silence (ofxtest::samples (0.05)));
    rig.set (ids::intensity, 100.0f);
    const auto out = rig.run (in, in, nullptr, nullptr, std::vector<int> { 1, 7, 31, 33, 64, 100, 1024 });
    OFX_CHECK (ofxtest::allFinite (out.l));
    OFX_CHECK (maxStepFrom (out.l, (size_t) ofxtest::samples (0.1)) < maxStepFrom (in, 0) * 1.4 + 0.002);
}

OFX_TEST (bounded_output)
{
    Rig<Plugin> rig;
    rig.set (ids::intensity, 100.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 4.0f, 3));
    OFX_CHECK (ofxtest::isBounded (out.l, 16.0f) && ofxtest::isBounded (out.r, 16.0f));
}

OFX_TEST (activity_leds_follow_activity)
{
    Rig<Plugin> rig;
    auto& m = rig.proc.getMeters();
    const float threshold = kLedThresholdDb;
    auto ledAfter = [&] (const Signal& sig, bool active)
    {
        rig.set (ids::active, active ? 1.0f : 0.0f);
        rig.run (ofxtest::silence (ofxtest::samples (0.1))); // let the switch settle
        m.take (kMeterLedL);
        m.take (kMeterLedR);
        rig.run (sig);
        return std::pair<float, float> { m.take (kMeterLedL), m.take (kMeterLedR) };
    };
    const auto quiet = ledAfter (ofxtest::silence (ofxtest::samples (0.5)), true);
    OFX_CHECK (quiet.first < threshold && quiet.second < threshold);
    const auto music = ofxtest::noise (ofxtest::samples (0.5), 0.1f, 5);
    const auto on = ledAfter (music, true);
    OFX_CHECK (on.first > threshold && on.second > threshold);
    const auto off = ledAfter (music, false);
    OFX_CHECK (off.first < threshold && off.second < threshold);
    // channel 2 silent, channel 1 playing: only LED 1 lights
    rig.set (ids::active, 1.0f);
    rig.run (ofxtest::silence (ofxtest::samples (0.1)));
    m.take (kMeterLedL);
    m.take (kMeterLedR);
    rig.run (music, ofxtest::silence ((int) music.size()), nullptr, nullptr, 480);
    OFX_CHECK (m.take (kMeterLedL) > threshold);
    OFX_CHECK (m.take (kMeterLedR) < threshold);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::analogizer::AnalogizerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::analogizer::AnalogizerProcessor>(); }
