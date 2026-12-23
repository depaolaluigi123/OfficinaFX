// Tests: TruePeakDetector, LoudnessMeter, Dither.
#include <ofx/dsp/Dither.h>
#include <ofx/dsp/LoudnessMeter.h>
#include <ofx/dsp/StereoCorrelation.h>
#include <ofx/dsp/TruePeakDetector.h>
#include <ofx/test/OfxTest.h>

using namespace ofx::dsp;
using namespace ofxtest;

OFX_TEST (true_peak_finds_inter_sample_peaks)
{
    // a sine at fs/4 with a 45 degree phase has samples of only +-0.707 but a true peak of 1.0
    const double fs = sampleRate();
    const auto in = sine (4000, fs / 4.0, 0.0, fs, kPi / 4.0);
    TruePeakDetector tp;
    for (float v : in)
        tp.process (v);
    OFX_CHECK_NEAR (peakLinear (in), 0.7071, 0.002);
    OFX_CHECK_NEAR (tp.getMaxPeakDb(), 0.0, 0.2);
}

OFX_TEST (true_peak_is_accurate_for_ordinary_signals)
{
    const auto in = sine (8000, 1000.0, -6.0);
    TruePeakDetector tp;
    for (float v : in)
        tp.process (v);
    OFX_CHECK_NEAR (tp.getMaxPeakDb(), -6.02, 0.1);

    TruePeakDetector dc; // a settled DC level has no overshoot (the step edge itself rings, as it should)
    double settled = 0.0;
    for (int i = 0; i < 400; ++i)
        settled = dc.process (0.5);
    OFX_CHECK_NEAR (settled, 0.5, 0.01);
}

namespace
{
void feed (LoudnessMeter& m, const Signal& l, const Signal& r)
{
    for (size_t pos = 0; pos < l.size(); pos += 480)
    {
        const int n = (int) std::min<size_t> (480, l.size() - pos);
        m.process (l.data() + pos, r.data() + pos, n);
    }
}
} // namespace

OFX_TEST (loudness_of_a_reference_sine)
{
    // 1 kHz, -20 dBFS peak on both channels = -20 LUFS (K-weighting is ~+0.7 dB there)
    LoudnessMeter m;
    m.prepare (sampleRate());
    const auto s = sine (samples (6.0), 1000.0, -20.0);
    feed (m, s, s);
    OFX_CHECK_NEAR (m.getMomentary(), -20.0, 0.2);
    OFX_CHECK_NEAR (m.getShortTerm(), -20.0, 0.2);
    OFX_CHECK_NEAR (m.getIntegrated(), -20.0, 0.2);
    OFX_CHECK (m.getLoudnessRange() < 0.5);
    OFX_CHECK_NEAR (m.getTruePeakDb(), -20.0, 0.2);

    // one channel only: 3 dB lower
    LoudnessMeter mono;
    mono.prepare (sampleRate());
    feed (mono, s, silence ((int) s.size()));
    OFX_CHECK_NEAR (mono.getIntegrated(), -23.0, 0.25);
}

OFX_TEST (loudness_k_weighting_shape)
{
    // low frequencies are attenuated by the 38 Hz high-pass, 10 kHz is boosted by the shelf
    auto loudnessAt = [] (double freq)
    {
        LoudnessMeter m;
        m.prepare (sampleRate());
        const auto s = sine (samples (3.0), freq, -20.0);
        feed (m, s, s);
        return m.getShortTerm();
    };
    OFX_CHECK (loudnessAt (30.0) < loudnessAt (1000.0) - 2.0);
    OFX_CHECK_NEAR (loudnessAt (10000.0) - loudnessAt (1000.0), 3.3, 0.8);
}

OFX_TEST (loudness_gating_and_range)
{
    // silence and very quiet passages must not influence the integrated value
    {
        LoudnessMeter m;
        m.prepare (sampleRate());
        const auto loud = sine (samples (4.0), 1000.0, -20.0);
        const auto quiet = sine (samples (4.0), 1000.0, -45.0);
        feed (m, loud, loud);
        feed (m, quiet, quiet);
        feed (m, silence (samples (3.0)), silence (samples (3.0)));
        OFX_CHECK_NEAR (m.getIntegrated(), -20.0, 0.3); // blocks straddling the level change count
    }
    // two levels 10 dB apart give a loudness range of about 10 LU
    {
        LoudnessMeter m;
        m.prepare (sampleRate());
        const auto a = sine (samples (8.0), 1000.0, -20.0);
        const auto b = sine (samples (8.0), 1000.0, -30.0);
        feed (m, a, a);
        feed (m, b, b);
        feed (m, a, a);
        const double lra = m.getLoudnessRange();
        OFX_CHECK (lra > 8.0 && lra < 12.0);
    }
    LoudnessMeter m;
    m.prepare (sampleRate());
    feed (m, sine (samples (1.0), 1000.0, -10.0), sine (samples (1.0), 1000.0, -10.0));
    m.reset();
    OFX_CHECK (m.getMomentary() < -100.0 && m.getIntegrated() < -100.0);
}

// ---------------------------------------------------------------------------------------- dither
OFX_TEST (dither_output_is_on_the_quantisation_grid)
{
    for (int bits : { 16, 20, 24 })
        for (auto shape : { Dither::Shaping::None, Dither::Shaping::Mild, Dither::Shaping::Strong })
        {
            Dither d;
            d.prepare (bits, shape, 2);
            const double scale = std::ldexp (1.0, bits - 1);
            bool onGrid = true, inRange = true;
            const auto in = noise (5000, 0.9f, 4);
            for (size_t i = 0; i < in.size(); ++i)
            {
                const double y = d.process (in[i], (int) (i & 1));
                const double q = y * scale;
                onGrid = onGrid && std::abs (q - std::round (q)) < 1.0e-9;
                inRange = inRange && y >= -1.0 && y < 1.0;
            }
            OFX_CHECK (onGrid && inRange);
        }
    Dither d; // full scale input must clip, not wrap
    d.prepare (16, Dither::Shaping::Strong, 1);
    for (int i = 0; i < 100; ++i)
        OFX_CHECK (d.process (1.5f, 0) <= 1.0f && d.process (-1.5f, 0) >= -1.0f);
}

OFX_TEST (dither_preserves_signals_below_one_lsb)
{
    // a constant of 0.3 LSB: without dither it rounds to 0, with TPDF dither the average survives
    const double lsb = 1.0 / 32768.0;
    Dither plain, dithered;
    plain.prepare (16, Dither::Shaping::None, 1);
    plain.setDitherEnabled (false);
    dithered.prepare (16, Dither::Shaping::None, 1);
    double sumPlain = 0.0, sumDither = 0.0;
    const int n = 200000;
    for (int i = 0; i < n; ++i)
    {
        sumPlain += plain.process ((float) (0.3 * lsb), 0);
        sumDither += dithered.process ((float) (0.3 * lsb), 0);
    }
    OFX_CHECK (sumPlain == 0.0);
    OFX_CHECK_NEAR (sumDither / n / lsb, 0.3, 0.02);
}

OFX_TEST (dither_noise_shaping_moves_noise_to_high_frequencies)
{
    auto lowBandNoise = [] (Dither::Shaping shape)
    {
        Dither d;
        d.prepare (16, shape, 1);
        const int n = 200000;
        // error signal = output - input, for an input that is a very quiet low-frequency sine
        const auto in = sine (n, 100.0, -90.0);
        std::vector<double> err ((size_t) n);
        for (int i = 0; i < n; ++i)
            err[(size_t) i] = d.process (in[(size_t) i], 0) - in[(size_t) i];
        // low-pass: Hann-weighted moving average over 64 samples measures the energy below ~fs/64
        double acc = 0.0, wsum = 0.0;
        int count = 0;
        std::vector<double> w (64);
        for (int k = 0; k < 64; ++k)
            wsum += w[(size_t) k] = 0.5 - 0.5 * std::cos (2.0 * kTestPi * (k + 0.5) / 64.0);
        for (int i = 64; i + 64 < n; i += 64)
        {
            double s = 0.0;
            for (int k = 0; k < 64; ++k)
                s += w[(size_t) k] * err[(size_t) (i + k)];
            acc += (s / wsum) * (s / wsum);
            ++count;
        }
        return 10.0 * std::log10 (acc / count + 1.0e-30);
    };
    const double none = lowBandNoise (Dither::Shaping::None);
    OFX_CHECK (lowBandNoise (Dither::Shaping::Mild) < none - 6.0);
    OFX_CHECK (lowBandNoise (Dither::Shaping::Strong) < none - 12.0);
}

OFX_TEST (stereo_correlation_extremes)
{
    const double fs = sampleRate();
    const int n = (int) (fs * 3.0);
    std::vector<float> a ((size_t) n), b ((size_t) n), neg ((size_t) n), quad ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double ph = 2.0 * 3.141592653589793 * 1000.0 * i / fs;
        a[(size_t) i] = (float) std::sin (ph);
        b[(size_t) i] = a[(size_t) i];
        neg[(size_t) i] = -a[(size_t) i];
        quad[(size_t) i] = (float) std::cos (ph);
    }
    StereoCorrelation c;
    c.prepare (fs);
    OFX_CHECK (c.get() == 0.0); // silence
    c.process (a.data(), b.data(), n);
    OFX_CHECK_NEAR (c.get(), 1.0, 1e-3);
    c.prepare (fs);
    c.process (a.data(), neg.data(), n);
    OFX_CHECK_NEAR (c.get(), -1.0, 1e-3);
    c.prepare (fs);
    c.process (a.data(), quad.data(), n);
    OFX_CHECK_NEAR (c.get(), 0.0, 0.02);
}