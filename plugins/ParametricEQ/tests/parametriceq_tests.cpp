#include <ofx/test/ProcessorTests.h>

#include <ParametricEQBands.h>
#include <ParametricEQIds.h>
#include <ParametricEQProcessor.h>

#include <ofx/dsp/Biquad.h>

#include <complex>

using namespace ofx::parametriceq;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ParametricEQProcessor;
constexpr double kPi = 3.14159265358979323846;

void setBand (Rig<Plugin>& r, int k, int type, double freq, double gain, double q, int slope = 1, int place = kStereo)
{
    r.set (ids::band (k, bpOn), 1.0f);
    r.set (ids::band (k, bpType), (float) type);
    r.set (ids::band (k, bpFreq), (float) freq);
    r.set (ids::band (k, bpGain), (float) gain);
    r.set (ids::band (k, bpQ), (float) q);
    r.set (ids::band (k, bpSlope), (float) slope);
    r.set (ids::band (k, bpPlace), (float) place);
}

double toneAmplitude (const Signal& s, double freq, size_t from)
{
    const double fs = ofxtest::sampleRate();
    double a = 0.0, b = 0.0;
    for (size_t i = from; i < s.size(); ++i)
    {
        const double w = 2.0 * kPi * freq * (double) i / fs;
        a += s[i] * std::sin (w);
        b += s[i] * std::cos (w);
    }
    return 2.0 * std::hypot (a, b) / (double) (s.size() - from);
}

/** Steady-state gain in dB of the plugin (left channel) for a sine. */
double toneGainDb (Rig<Plugin>& rig, double freq, double seconds = 0.6)
{
    const int n = ofxtest::samples (seconds);
    const auto in = ofxtest::sine (n, freq, -20.0);
    const auto out = rig.run (in);
    const size_t from = (size_t) n - (size_t) ofxtest::samples (0.2);
    return ofxtest::toDb (toneAmplitude (out.l, freq, from) / toneAmplitude (in, freq, from));
}

double analogBellDb (double f, double f0, double gainDb, double q)
{
    const double A = std::pow (10.0, gainDb / 40.0), w = f / f0;
    const std::complex<double> num (1.0 - w * w, w * A / q), den (1.0 - w * w, w / (A * q));
    return 20.0 * std::log10 (std::abs (num) / std::abs (den));
}

Signal pinkNoise (int n, unsigned seed)
{
    const auto white = ofxtest::noise (n, 1.0f, seed);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    Signal out ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double w = white[(size_t) i];
        b0 = 0.99886 * b0 + w * 0.0555179;
        b1 = 0.99332 * b1 + w * 0.0750759;
        b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856;
        b4 = 0.55000 * b4 + w * 0.5329522;
        b5 = -0.7616 * b5 - w * 0.0168980;
        out[(size_t) i] = (float) (0.1 * (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362));
        b6 = w * 0.115926;
    }
    return out;
}

void setupLinear (Rig<Plugin>& rig, int quality = 0)
{
    rig.set (ids::phaseMode, (float) kLinear);
    rig.set (ids::linearQuality, (float) quality);
    OFX_CHECK (rig.proc.waitForLinearPhase());
}
} // namespace

OFX_TEST (bell_zero_latency_matches_cookbook)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 6.0, 1.0);
    const double fs = ofxtest::sampleRate();
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 6.0, 0.1);
    const auto c = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::Peak, fs, 1000.0, 1.0, 6.0);
    for (double f : { 100.0, 400.0, 700.0, 1500.0, 3000.0, 8000.0 })
        OFX_CHECK_NEAR (toneGainDb (rig, f), ofxtest::toDb (ofx::dsp::biquadMagnitude (c, fs, f)), 0.1);
}

OFX_TEST (natural_mode_matches_analog_prototype)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    rig.set (ids::phaseMode, (float) kNatural);
    const double limit = 0.9 * fs * 0.5;
    for (double gain : { 6.0, -8.0 })
        for (double q : { 1.0, 3.0 })
        {
            setBand (rig, 0, kBell, 18000.0, gain, q);
            for (double f : { 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 17000.0, 18000.0, 19000.0 })
                if (f <= limit)
                    OFX_CHECK_NEAR (toneGainDb (rig, f), analogBellDb (f, 18000.0, gain, q), 0.5);
        }
}

OFX_TEST (matched_design_vs_analog_sweep)
{
    const double fs = ofxtest::sampleRate();
    const double limit = 0.9 * fs * 0.5;
    double worst = 0.0;
    for (double f0 : { 1000.0, 8000.0, 16000.0, 18000.0 })
        for (double g : { -12.0, 12.0 })
            for (double q : { 0.5, 1.0, 4.0 })
            {
                SectionSet set;
                designBand ({ kBell, f0, g, q, 1 }, fs, DesignMode::Matched, set);
                SectionSet bil;
                designBand ({ kBell, f0, g, q, 1 }, fs, DesignMode::Bilinear, bil);
                double here = 0.0, hereBil = 0.0;
                for (double f = 50.0; f < limit; f *= 1.07)
                {
                    const double ref = analogBellDb (f, f0, g, q);
                    here = std::max (here, std::abs (setMagnitudeDb (set, fs, f) - ref));
                    hereBil = std::max (hereBil, std::abs (setMagnitudeDb (bil, fs, f) - ref));
                }
                // the matched design is never worse than the bilinear one and stays close to the analog curve
                OFX_CHECK (here <= hereBil + 0.05);
                OFX_CHECK (here <= (f0 <= 8000.0 ? 0.75 : 2.0));
                worst = std::max (worst, here);
            }
    OFX_CHECK (worst <= 2.0);
}

OFX_TEST (cut_slopes_one_octave_beyond_cutoff)
{
    for (int mode : { (int) kZeroLatency, (int) kNatural })
        for (int slope = 0; slope < kNumSlopes; ++slope)
            for (int type : { (int) kLowCut, (int) kHighCut })
            {
                Rig<Plugin> rig;
                rig.set (ids::phaseMode, (float) mode);
                setBand (rig, 0, type, 1000.0, 0.0, 0.7071, slope);
                const double nominal = -6.0 * (cutOrder (slope));
                const double f = type == kLowCut ? 500.0 : 2000.0;
                const double measured = toneGainDb (rig, f, 0.8);
                OFX_CHECK_NEAR (measured, nominal, 1.5);
                if (std::abs (measured - nominal) > 1.5)
                    std::printf ("    mode %d type %d slope %d: %f vs %f\n", mode, type, slope, measured, nominal);
            }
}

OFX_TEST (side_band_leaves_mono_untouched)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 12.0, 1.0, 1, kSide);
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.3f, 3);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i]));
    OFX_CHECK (maxDiff < 1.0e-6);

    // and it does act on the side signal
    Rig<Plugin> rig2;
    setBand (rig2, 0, kBell, 1000.0, 12.0, 1.0, 1, kSide);
    const auto l = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -20.0);
    Signal r (l.size());
    for (size_t i = 0; i < l.size(); ++i)
        r[i] = -l[i]; // pure side
    const auto o = rig2.run (l, r);
    OFX_CHECK (ofxtest::peakDbTail (o.l, 0.1) - ofxtest::peakDbTail (l, 0.1) > 11.0);
}

OFX_TEST (left_band_only_affects_left)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 9.0, 1.0, 1, kLeft);
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -20.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.1) - ofxtest::peakDbTail (in, 0.1), 9.0, 0.3);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.r, 0.1) - ofxtest::peakDbTail (in, 0.1), 0.0, 0.05);
}

OFX_TEST (all_bands_off_is_transparent)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.5f, 8);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (linear_phase_impulse_is_symmetric_and_latency_matches)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 6.0, 1.0);
    setBand (rig, 1, kHighShelf, 6000.0, 4.0, 0.7);
    setupLinear (rig, 0);
    const int latency = rig.proc.getLatencySamples();
    OFX_CHECK (latency == Plugin::latencyFor (kLinear, 0, ofxtest::sampleRate()));
    const int pos = 4000;
    const auto out = rig.run (ofxtest::impulse (pos + 2 * latency + 3000, pos, 0.5f), 333);
    const int peak = (int) ofxtest::peakPosition (out.l);
    OFX_CHECK (std::abs (peak - (pos + latency)) <= 1);
    const double peakValue = std::abs (out.l[(size_t) peak]);
    double asym = 0.0;
    const int centre = pos + latency;
    for (int k = 1; k < latency - 8; ++k)
        asym = std::max (asym, (double) std::abs (out.l[(size_t) (centre + k)] - out.l[(size_t) (centre - k)]));
    OFX_CHECK (asym < 1.0e-4 * peakValue + 1.0e-7);
    // the response really has the +6 dB bell: energy of the IR at 1 kHz
    double a = 0, b = 0;
    for (size_t i = 0; i < out.l.size(); ++i)
    {
        const double w = 2.0 * kPi * 1000.0 * (double) ((int) i - centre) / ofxtest::sampleRate();
        a += out.l[i] * std::cos (w);
        b += out.l[i] * std::sin (w);
    }
    OFX_CHECK_NEAR (ofxtest::toDb (std::hypot (a, b) / 0.5), 6.0, 1.0);
}

OFX_TEST (linear_phase_flat_is_a_pure_delay)
{
    Rig<Plugin> rig;
    setupLinear (rig, 0);
    const int latency = rig.proc.getLatencySamples();
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.4f, 12);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = (size_t) ofxtest::samples (0.1) + (size_t) latency; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
    OFX_CHECK (maxDiff < 1.0e-4);
}

OFX_TEST (linear_phase_mid_side_paths)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 12.0, 1.0, 1, kSide);
    setupLinear (rig, 0);
    const auto l = ofxtest::sine (ofxtest::samples (0.6), 1000.0, -20.0);
    // mono signal: untouched (only delayed)
    const auto out = rig.run (l);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.1) - ofxtest::peakDbTail (l, 0.1), 0.0, 0.1);
    Signal r (l.size());
    for (size_t i = 0; i < l.size(); ++i)
        r[i] = -l[i];
    const auto o = rig.run (l, r);
    OFX_CHECK (ofxtest::peakDbTail (o.l, 0.1) - ofxtest::peakDbTail (l, 0.1) > 10.0);
}

OFX_TEST (auto_gain_keeps_pink_noise_level)
{
    const auto in = pinkNoise (ofxtest::samples (3.0), 5);
    const size_t from = (size_t) ofxtest::samples (1.0);
    Rig<Plugin> plain;
    setBand (plain, 0, kBell, 1000.0, 6.0, 0.5);
    const auto withoutAuto = plain.run (in);
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 6.0, 0.5);
    rig.set (ids::autoGain, 1.0f);
    const auto out = rig.run (in);
    const double ref = ofxtest::rmsDb (in, from);
    OFX_CHECK (ofxtest::rmsDb (withoutAuto.l, from) - ref > 1.0);
    OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, from) - ref, 0.0, 1.0);
}

OFX_TEST (dynamic_band_moves_with_level)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 0.0, 1.0);
    rig.set (ids::band (0, bpDyn), 1.0f);
    rig.set (ids::band (0, bpDynThr), -30.0f);
    rig.set (ids::band (0, bpDynRange), -12.0f);
    rig.set (ids::band (0, bpDynAttack), 1.0f);
    rig.set (ids::band (0, bpDynRelease), 50.0f);
    const double quiet = toneGainDb (rig, 1000.0, 0.8); // -20 dB peak sine is above -30 dB: reduced
    OFX_CHECK (quiet < -6.0);
    const auto soft = ofxtest::sine (ofxtest::samples (0.8), 1000.0, -60.0);
    const auto out = rig.run (soft);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.1) - ofxtest::peakDbTail (soft, 0.1), 0.0, 0.5);
}

OFX_TEST (ab_slots_swap_and_copy)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 6.0, 1.0);
    rig.set (ids::abState, 1.0f);
    OFX_CHECK (rig.get (ids::band (0, bpOn)) > 0.5f); // B starts as a copy of A
    rig.set (ids::band (0, bpGain), -4.0f);
    rig.set (ids::abState, 0.0f);
    OFX_CHECK_NEAR (rig.get (ids::band (0, bpGain)), 6.0, 0.05);
    rig.set (ids::abState, 1.0f);
    OFX_CHECK_NEAR (rig.get (ids::band (0, bpGain)), -4.0, 0.05);
    rig.set (ids::band (0, bpGain), 2.0f);
    rig.proc.copyActiveToOther();
    rig.set (ids::abState, 0.0f);
    OFX_CHECK_NEAR (rig.get (ids::band (0, bpGain)), 2.0, 0.05);
}

OFX_TEST (gain_scale_and_output_stage)
{
    Rig<Plugin> rig;
    setBand (rig, 0, kBell, 1000.0, 8.0, 1.0);
    rig.set (ids::gainScale, 50.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 4.0, 0.15);
    rig.set (ids::gainScale, -100.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), -8.0, 0.15);

    Rig<Plugin> r2;
    r2.set (ids::phaseInvL, 1.0f);
    r2.set (ids::outGain, 6.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.3), 500.0, -20.0);
    const auto o = r2.run (in);
    const size_t i = in.size() - 100;
    OFX_CHECK_NEAR (o.l[i], -in[i] * 1.99526, 1.0e-4);
    OFX_CHECK_NEAR (o.r[i], in[i] * 1.99526, 1.0e-4);

    Rig<Plugin> r3;
    r3.set (ids::outPan, 100.0f);
    const auto p = r3.run (in);
    OFX_CHECK (ofxtest::peakDbTail (p.l, 0.1) < -100.0);
    OFX_CHECK (ofxtest::peakDbTail (p.r, 0.1) > ofxtest::peakDbTail (in, 0.1) + 2.9);
}

OFX_TEST (character_stages)
{
    Rig<Plugin> rig;
    rig.set (ids::character, (float) kSubtle);
    const auto quiet = ofxtest::sine (ofxtest::samples (0.3), 1000.0, -40.0);
    const auto q = rig.run (quiet);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (q.l, 0.1) - ofxtest::peakDbTail (quiet, 0.1), 0.0, 0.1);
    const auto loud = ofxtest::sine (ofxtest::samples (0.3), 1000.0, 0.0);
    const auto l = rig.run (loud);
    const double diff = ofxtest::peakDbTail (l.l, 0.1) - ofxtest::peakDbTail (loud, 0.1);
    OFX_CHECK (diff < -0.05 && diff > -3.0);
    Rig<Plugin> warm;
    warm.set (ids::character, (float) kWarm);
    const auto w = warm.run (loud);
    OFX_CHECK (ofxtest::isBounded (w.l, 2.0f));
}

OFX_TEST (latency_by_mode)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
    rig.set (ids::phaseMode, (float) kNatural);
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
    rig.set (ids::phaseMode, (float) kLinear);
    OFX_CHECK (rig.proc.getLatencySamples() > 500);
    rig.set (ids::linearQuality, 3.0f);
    OFX_CHECK (rig.proc.getLatencySamples() > 5000);
}

OFX_TEST (linear_latency_matches_impulse)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { setupLinear (r, 0); }, 1);
}

OFX_TEST (mono_mode_with_all_placements)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono",
                                      [] (Rig<Plugin>& r)
                                      {
                                          setBand (r, 0, kBell, 800.0, 6.0, 1.0, 1, kLeft);
                                          setBand (r, 1, kBell, 2000.0, -6.0, 1.0, 1, kMid);
                                          setBand (r, 2, kBell, 4000.0, 6.0, 1.0, 1, kSide);
                                      });
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (bypass_linear) { ofxtest::checkBypass<Plugin> ([] (Rig<Plugin>& r) { setupLinear (r, 1); }); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::parametriceq::ParametricEQProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::parametriceq::ParametricEQProcessor>(); }
