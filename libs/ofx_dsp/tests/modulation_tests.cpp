// Tests: Lfo, TempoSync, EnvelopeFollower, FractionalDelay, SvfFilter, Waveshaper.
#include <ofx/dsp/EnvelopeFollower.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>
#include <ofx/dsp/Waveshaper.h>
#include <ofx/test/OfxTest.h>

using namespace ofx::dsp;
using namespace ofxtest;

namespace
{
std::vector<double> runLfo (Lfo& lfo, int n)
{
    std::vector<double> v ((size_t) n);
    for (auto& x : v)
        x = lfo.next();
    return v;
}

int countRisingZeroCrossings (const std::vector<double>& v)
{
    int c = 0;
    for (size_t i = 1; i < v.size(); ++i)
        c += (v[i - 1] < 0.0 && v[i] >= 0.0) ? 1 : 0;
    return c;
}
} // namespace

OFX_TEST (lfo_shapes_have_the_right_range_and_period)
{
    const double fs = sampleRate();
    for (auto shape : { LfoShape::Sine, LfoShape::Triangle, LfoShape::SawUp, LfoShape::SawDown, LfoShape::Square })
    {
        Lfo lfo;
        lfo.prepare (fs);
        lfo.setShape (shape);
        lfo.setFrequency (5.0);
        const auto v = runLfo (lfo, (int) (fs * 2.0));
        const double lo = *std::min_element (v.begin(), v.end()), hi = *std::max_element (v.begin(), v.end());
        OFX_CHECK (hi <= 1.0 + 1e-9 && lo >= -1.0 - 1e-9);
        OFX_CHECK (hi > 0.98 && lo < -0.98);
        OFX_CHECK (std::abs (countRisingZeroCrossings (v) - 10) <= 1); // 5 Hz for 2 s
    }
    // sine starts at 0 and rises, saw up starts at -1, square starts high
    Lfo a;
    a.prepare (fs);
    a.setFrequency (1.0);
    OFX_CHECK_NEAR (a.next(), 0.0, 1e-12);
    Lfo b;
    b.prepare (fs);
    b.setShape (LfoShape::SawUp);
    OFX_CHECK_NEAR (b.next(), -1.0, 1e-12);
}

OFX_TEST (lfo_phase_offset_and_random_shapes)
{
    const double fs = sampleRate();
    Lfo a, b;
    a.prepare (fs);
    b.prepare (fs);
    a.setFrequency (2.0);
    b.setFrequency (2.0);
    b.setPhaseOffset (0.25); // quarter cycle ahead: sine -> cosine
    a.next();
    OFX_CHECK_NEAR (b.next(), 1.0, 1e-9);

    Lfo sh;
    sh.prepare (fs);
    sh.setShape (LfoShape::SampleHold);
    sh.setFrequency (4.0);
    const auto v = runLfo (sh, (int) fs);
    int changes = 0;
    for (size_t i = 1; i < v.size(); ++i)
        changes += v[i] != v[i - 1] ? 1 : 0;
    OFX_CHECK (changes >= 3 && changes <= 5); // 4 cycles -> about 4 new values, constant in between

    Lfo sm;
    sm.prepare (fs);
    sm.setShape (LfoShape::SmoothRandom);
    sm.setFrequency (4.0);
    const auto w = runLfo (sm, (int) fs);
    double maxJump = 0.0;
    for (size_t i = 1; i < w.size(); ++i)
        maxJump = std::max (maxJump, std::abs (w[i] - w[i - 1]));
    OFX_CHECK (maxJump < 0.01);
}

OFX_TEST (lfo_tempo_sync)
{
    // 1/4 note at 120 BPM = 2 Hz; dotted 1/8 = 0.75 beat; triplet 1/4 = 2/3 beat; 1 bar of 4/4 = 4 beats
    OFX_CHECK_NEAR (beatsToHz (120.0, noteBeats (NoteDivision::N1_4)), 2.0, 1e-12);
    OFX_CHECK_NEAR (noteBeats (NoteDivision::N1_8, NoteModifier::Dotted), 0.75, 1e-12);
    OFX_CHECK_NEAR (noteBeats (NoteDivision::N1_4, NoteModifier::Triplet), 2.0 / 3.0, 1e-12);
    OFX_CHECK_NEAR (noteBeats (NoteDivision::N1_64), 0.0625, 1e-12);
    OFX_CHECK_NEAR (noteBeats (NoteDivision::Bars8), 32.0, 1e-12);

    Lfo lfo;
    lfo.prepare (sampleRate());
    lfo.setTempoSync (90.0, noteBeats (NoteDivision::N1_2)); // 90 BPM, half note = 2 beats -> 0.75 Hz
    const auto v = runLfo (lfo, (int) (sampleRate() * 4.0));
    OFX_CHECK (std::abs (countRisingZeroCrossings (v) - 3) <= 1);

    // locking to the host position puts the phase where the timeline says
    Lfo locked;
    locked.prepare (sampleRate());
    locked.lockToPpq (1.5, 4.0); // 1.5 beats into a 4-beat cycle
    OFX_CHECK_NEAR (locked.getPhase(), 0.375, 1e-12);
}

namespace
{
struct FakePlayHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override { return info; }
    juce::Optional<PositionInfo> info;
};
} // namespace

OFX_TEST (tempo_sync_reads_the_host_safely)
{
    const auto fallback = readHostTempo (nullptr);
    OFX_CHECK (fallback.bpm == 120.0 && ! fallback.hasPpq && ! fallback.playing);

    FakePlayHead head; // no information at all
    OFX_CHECK (readHostTempo (&head).bpm == 120.0);

    juce::AudioPlayHead::PositionInfo info;
    info.setBpm (93.5);
    info.setPpqPosition (12.25);
    info.setIsPlaying (true);
    info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 6, 8 });
    head.info = info;
    const auto t = readHostTempo (&head);
    OFX_CHECK_NEAR (t.bpm, 93.5, 1e-9);
    OFX_CHECK (t.hasPpq && std::abs (t.ppq - 12.25) < 1e-12 && t.playing);
    OFX_CHECK (t.numerator == 6 && t.denominator == 8);
    OFX_CHECK_NEAR (t.beatsPerBar(), 3.0, 1e-12);

    juce::AudioPlayHead::PositionInfo bad;
    bad.setBpm (0.0);
    bad.setPpqPosition (std::numeric_limits<double>::quiet_NaN());
    head.info = bad;
    const auto u = readHostTempo (&head);
    OFX_CHECK (u.bpm == 120.0 && ! u.hasPpq);
    OFX_CHECK_NEAR (beatsToSamples (120.0, 1.0, 48000.0), 24000.0, 1e-9);
}

OFX_TEST (envelope_follower_time_constants_and_levels)
{
    const double fs = sampleRate();
    EnvelopeFollower e;
    e.prepare (fs);
    e.setAttackMs (10.0);
    e.setReleaseMs (50.0);
    // step to 1: 63.2% after one attack time constant
    double v = 0.0;
    for (int i = 0; i < (int) (0.010 * fs); ++i)
        v = e.process (1.0);
    OFX_CHECK_NEAR (v, 0.632, 0.02);
    for (int i = 0; i < (int) (0.5 * fs); ++i)
        v = e.process (1.0);
    OFX_CHECK_NEAR (v, 1.0, 1e-3);
    // release: back to 36.8% after one release time constant
    for (int i = 0; i < (int) (0.050 * fs); ++i)
        v = e.process (0.0);
    OFX_CHECK_NEAR (v, 0.368, 0.02);

    // RMS of a sine is amplitude / sqrt(2); dB output works
    EnvelopeFollower r;
    r.prepare (fs);
    r.setMode (EnvelopeFollower::Mode::Rms);
    r.setAttackMs (20.0);
    r.setReleaseMs (20.0);
    const auto s = sine (samples (1.0), 500.0, 0.0);
    double last = 0.0;
    for (float x : s)
        last = r.process (x);
    OFX_CHECK_NEAR (last, 0.7071, 0.01);
    OFX_CHECK_NEAR (gainToDb (last), -3.01, 0.15);
}

OFX_TEST (fractional_delay_interpolation)
{
    const double fs = sampleRate();
    FractionalDelay d;
    d.prepare (4000);
    // integer delay is exact
    for (int i = 0; i < 300; ++i)
    {
        const double y = d.process ((double) (i + 1), 25.0);
        OFX_CHECK (y == (i >= 25 ? (double) (i + 1 - 25) : 0.0));
    }
    // fractional delays of a low-frequency sine: error well below -60 dB
    for (auto mode : { FractionalDelay::Interpolation::Hermite, FractionalDelay::Interpolation::Allpass })
    {
        FractionalDelay f;
        f.prepare (4000);
        f.setInterpolation (mode);
        const double delay = 37.3, freq = 300.0;
        double err = 0.0;
        for (int i = 0; i < 6000; ++i)
        {
            const double y = f.process (std::sin (kTwoPi * freq * i / fs), delay);
            if (i > 400)
                err = std::max (err, std::abs (y - std::sin (kTwoPi * freq * (i - delay) / fs)));
        }
        OFX_CHECK (err < (mode == FractionalDelay::Interpolation::Hermite ? 2.0e-3 : 6.0e-3));
    }
    // modulated delay stays bounded and smooth
    FractionalDelay m;
    m.prepare (2000);
    double maxStep = 0.0, prev = 0.0;
    for (int i = 0; i < 20000; ++i)
    {
        const double y = m.process (std::sin (kTwoPi * 200.0 * i / fs), 500.0 + 200.0 * std::sin (0.001 * i));
        maxStep = std::max (maxStep, std::abs (y - prev));
        prev = y;
        OFX_CHECK (std::abs (y) < 1.1);
        if (failureCount() > 0)
            break;
    }
    OFX_CHECK (maxStep < 0.2);
}

OFX_TEST (svf_filter_responses)
{
    const double fs = sampleRate();
    auto gain = [&] (SvfFilter::Mode mode, double fc, double q, double gdb, double f)
    {
        SvfFilter s;
        s.prepare (fs);
        s.set (mode, fc, q, gdb);
        return measureGainDb ([&] (float x) { return (float) s.process (x); }, f);
    };
    using M = SvfFilter::Mode;
    OFX_CHECK_NEAR (gain (M::LowPass, 1000.0, 0.7071, 0.0, 1000.0), -3.01, 0.1);
    OFX_CHECK_NEAR (gain (M::LowPass, 1000.0, 0.7071, 0.0, 50.0), 0.0, 0.05);
    OFX_CHECK (gain (M::LowPass, 1000.0, 0.7071, 0.0, 8000.0) < -30.0);
    OFX_CHECK_NEAR (gain (M::HighPass, 1000.0, 0.7071, 0.0, 1000.0), -3.01, 0.1);
    OFX_CHECK_NEAR (gain (M::HighPass, 1000.0, 0.7071, 0.0, 10000.0), 0.0, 0.1);
    OFX_CHECK_NEAR (gain (M::BandPass, 1000.0, 2.0, 0.0, 1000.0), 0.0, 0.1);
    OFX_CHECK (gain (M::Notch, 1000.0, 4.0, 0.0, 1000.0) < -50.0);
    OFX_CHECK_NEAR (gain (M::Notch, 1000.0, 4.0, 0.0, 100.0), 0.0, 0.2);
    OFX_CHECK_NEAR (gain (M::AllPass, 1000.0, 1.0, 0.0, 300.0), 0.0, 0.05);
    OFX_CHECK_NEAR (gain (M::Bell, 1000.0, 1.0, 9.0, 1000.0), 9.0, 0.15);
    OFX_CHECK_NEAR (gain (M::Bell, 1000.0, 1.0, 9.0, 30.0), 0.0, 0.2);
    OFX_CHECK_NEAR (gain (M::LowShelf, 500.0, 0.7071, 6.0, 30.0), 6.0, 0.15);
    OFX_CHECK_NEAR (gain (M::LowShelf, 500.0, 0.7071, 6.0, 8000.0), 0.0, 0.15);
    OFX_CHECK_NEAR (gain (M::HighShelf, 4000.0, 0.7071, -8.0, 15000.0), -8.0, 0.4);
    OFX_CHECK_NEAR (gain (M::HighShelf, 4000.0, 0.7071, -8.0, 100.0), 0.0, 0.15);
    OFX_CHECK (gain (M::Peak, 1000.0, 5.0, 0.0, 1000.0) > 10.0);
}

OFX_TEST (svf_filter_is_stable_under_fast_modulation)
{
    SvfFilter s;
    s.prepare (sampleRate());
    std::mt19937 rng (5);
    std::uniform_real_distribution<double> u (0.0, 1.0);
    double worst = 0.0;
    const auto in = noise (samples (0.5), 1.0f, 2);
    for (size_t i = 0; i < in.size(); ++i)
    {
        s.set (static_cast<SvfFilter::Mode> (i / 20000 % 9), 20.0 * std::pow (1000.0, u (rng)), 0.5 + 8.0 * u (rng),
               -12.0 + 24.0 * u (rng));
        worst = std::max (worst, std::abs (s.process (in[i])));
    }
    OFX_CHECK (std::isfinite (worst) && worst < 200.0);
}

OFX_TEST (waveshaper_curves)
{
    using T = ShapeType;
    for (auto t : { T::Tanh, T::SoftClip, T::Asymmetric, T::HardClip, T::Foldback, T::Arctan })
    {
        // unit slope at the origin, bounded output for any input
        OFX_CHECK_NEAR ((shapeSample (t, 1.0e-4) - shapeSample (t, -1.0e-4)) / 2.0e-4, 1.0, 1.0e-3);
        for (double x = -50.0; x <= 50.0; x += 0.37)
            OFX_CHECK (std::abs (shapeSample (t, x)) <= 1.0 + 1e-9);
    }
    // odd symmetry of the symmetric curves, asymmetry of the tube-like one
    for (auto t : { T::Tanh, T::SoftClip, T::HardClip, T::Foldback, T::Arctan })
        OFX_CHECK_NEAR (shapeSample (t, 0.77), -shapeSample (t, -0.77), 1e-12);
    OFX_CHECK (std::abs (shapeSample (T::Asymmetric, 0.8) + shapeSample (T::Asymmetric, -0.8)) > 0.05);
    OFX_CHECK_NEAR (shapeSample (T::SoftClip, 1.5), 1.0, 1e-12);
    OFX_CHECK_NEAR (shapeSample (T::Foldback, 1.5), 0.5, 1e-12);
    OFX_CHECK_NEAR (shapeSample (T::HardClip, 3.0), 1.0, 1e-12);

    // the DC blocker removes the offset created by the asymmetric curve
    Waveshaper w;
    w.prepare (sampleRate());
    w.setType (T::Asymmetric);
    w.setDriveDb (12.0);
    double mean = 0.0;
    const auto in = sine (samples (1.5), 200.0, -6.0);
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double y = w.process (in[i]);
        if (i > in.size() / 2)
            mean += y;
    }
    OFX_CHECK (std::abs (mean / (in.size() - in.size() / 2 - 1)) < 0.01);
    Waveshaper raw;
    raw.prepare (sampleRate());
    raw.setType (T::Asymmetric);
    raw.setDriveDb (12.0);
    raw.setDcBlocker (false);
    double rawMean = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        rawMean += raw.process (in[i]);
    OFX_CHECK (std::abs (rawMean / in.size()) > 0.03);
}
