// Tests: Fft, PartitionedConvolver (kernel swap), LinearPhaseEq.
#include <ofx/dsp/Fft.h>
#include <ofx/dsp/LinearPhaseEq.h>
#include <ofx/dsp/PartitionedConvolver.h>
#include <ofx/test/OfxTest.h>

using namespace ofx::dsp;
using namespace ofxtest;

OFX_TEST (fft_roundtrip_and_known_spectra)
{
    Fft fft (8);
    std::mt19937 rng (1);
    std::uniform_real_distribution<double> d (-1.0, 1.0);
    std::vector<Cpx> x (256), orig;
    for (auto& v : x)
        v = { d (rng), d (rng) };
    orig = x;
    fft.forward (x.data());
    fft.inverse (x.data());
    double err = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
        err = std::max ({ err, std::abs (x[i].re - orig[i].re), std::abs (x[i].im - orig[i].im) });
    OFX_CHECK (err < 1.0e-12);

    // impulse -> flat spectrum; cosine in bin 5 -> two lines
    std::vector<Cpx> imp (256);
    imp[0] = { 1.0, 0.0 };
    fft.forward (imp.data());
    OFX_CHECK_NEAR (imp[17].re, 1.0, 1e-12);
    std::vector<Cpx> cosine (256);
    for (int i = 0; i < 256; ++i)
        cosine[(size_t) i] = { std::cos (kTwoPi * 5 * i / 256), 0.0 };
    fft.forward (cosine.data());
    OFX_CHECK_NEAR (cosine[5].re, 128.0, 1e-9);
    OFX_CHECK_NEAR (cosine[6].re, 0.0, 1e-9);
}

OFX_TEST (convolver_matches_direct_convolution)
{
    const int P = 64, L = 700;
    std::mt19937 rng (3);
    std::uniform_real_distribution<double> d (-0.1, 0.1);
    std::vector<double> kernel ((size_t) L);
    for (auto& v : kernel)
        v = d (rng);

    PartitionedConvolver conv;
    conv.prepare (P, 1024);
    OFX_CHECK (conv.submitKernel (kernel.data(), L));

    const auto in = noise (3000, 0.5f, 8);
    const auto out = processBlocks (in, [&] (float* x, int n) { conv.process (x, x, n); });

    // the kernel is picked up at the first block boundary, so compare after that block
    double maxErr = 0.0;
    for (int i = 4 * P; i < 3000; ++i)
    {
        double ref = 0.0;
        for (int k = 0; k < L && k <= i - P; ++k)
            ref += kernel[(size_t) k] * in[(size_t) (i - P - k)];
        maxErr = std::max (maxErr, std::abs (ref - out[(size_t) i]));
    }
    OFX_CHECK (maxErr < 1.0e-4);
    OFX_CHECK (conv.getLatencySamples() == P);
}

OFX_TEST (convolver_kernel_swap_is_seamless)
{
    PartitionedConvolver conv;
    conv.prepare (128, 512);
    std::vector<double> unit (1, 1.0), half (1, 0.5);
    conv.submitKernel (unit.data(), 1);

    const auto in = sine (samples (0.6), 440.0, -6.0);
    Signal out = in;
    size_t pos = 0;
    bool swapped = false;
    double maxStep = 0.0;
    float last = 0.0f;
    while (pos < out.size())
    {
        const int n = (int) std::min<size_t> (100, out.size() - pos);
        conv.process (out.data() + pos, out.data() + pos, n);
        for (int i = 0; i < n; ++i)
        {
            maxStep = std::max (maxStep, (double) std::abs (out[pos + (size_t) i] - last));
            last = out[pos + (size_t) i];
        }
        pos += (size_t) n;
        if (! swapped && pos > out.size() / 2)
            swapped = conv.submitKernel (half.data(), 1);
    }
    OFX_CHECK (swapped);
    OFX_CHECK (conv.isIdle());
    OFX_CHECK (peakDb (out) < -5.9);              // never louder than the input
    OFX_CHECK (maxStep < 0.1);                    // a cross-fade, not a jump
    // final level is half of the input level (-6 dB)
    OFX_CHECK_NEAR (peakDb (out, out.size() - 2000, out.size()), -12.02, 0.2);
}

namespace
{
double lpGainDb (LinearPhaseEq& eq, double freq)
{
    eq.reset();
    const int n = samples (0.6) + eq.getLatencySamples();
    const auto in = sine (n, freq, -10.0);
    const auto out = processBlocks (in, [&] (float* x, int count) { float* ch[1] = { x }; eq.process (ch, count); });
    const size_t from = (size_t) (n - samples (0.15));
    return peakDb (out, from, out.size()) - peakDb (in, from, in.size());
}
} // namespace

OFX_TEST (linear_phase_eq_flat_is_a_pure_delay)
{
    LinearPhaseEq eq;
    eq.prepare (sampleRate(), 1, LinearPhaseEq::Quality::Low);
    OFX_CHECK (eq.setMagnitudeResponse ([] (double) { return 1.0; }));
    const auto in = noise (samples (0.5), 0.5f, 2);
    const auto out = processBlocks (in, [&] (float* x, int n) { float* ch[1] = { x }; eq.process (ch, n); });
    const int latency = eq.getLatencySamples();
    OFX_CHECK (latency == 256 + 511);
    Signal ref (in.size(), 0.0f);
    for (size_t i = (size_t) latency; i < in.size(); ++i)
        ref[i] = in[i - (size_t) latency];
    Signal a (out.begin() + 2048, out.end()), b (ref.begin() + 2048, ref.end());
    OFX_CHECK (nullDb (a, b) < -70.0);
}

OFX_TEST (linear_phase_eq_follows_the_requested_magnitude)
{
    LinearPhaseEq eq;
    eq.prepare (sampleRate(), 1, LinearPhaseEq::Quality::Medium);
    // +12 dB bell around 2 kHz, 1 octave wide (Gaussian in log frequency)
    OFX_CHECK (eq.setMagnitudeResponse (
        [] (double hz)
        {
            const double o = std::log2 (std::max (hz, 1.0) / 2000.0);
            return fromDb (12.0 * std::exp (-o * o / 0.5));
        }));
    OFX_CHECK_NEAR (lpGainDb (eq, 2000.0), 12.0, 1.0);
    OFX_CHECK_NEAR (lpGainDb (eq, 200.0), 0.0, 0.6);
    OFX_CHECK_NEAR (lpGainDb (eq, 12000.0), 0.0, 0.6);
    OFX_CHECK_NEAR (lpGainDb (eq, 1000.0), 12.0 * std::exp (-1.0 / 0.5), 1.0);
}

OFX_TEST (linear_phase_eq_redesign_while_running)
{
    LinearPhaseEq eq;
    eq.prepare (sampleRate(), 2, LinearPhaseEq::Quality::Low);
    std::vector<float> a = noise (samples (0.8), 0.3f, 1), b = a;
    float* ch[2];
    size_t pos = 0;
    int redesigns = 0;
    bool finite = true;
    while (pos < a.size())
    {
        const int n = (int) std::min<size_t> (97, a.size() - pos);
        ch[0] = a.data() + pos;
        ch[1] = b.data() + pos;
        eq.process (ch, n);
        for (int i = 0; i < n; ++i)
            finite = finite && std::isfinite (a[pos + (size_t) i]) && std::abs (a[pos + (size_t) i]) < 4.0f;
        pos += (size_t) n;
        // a "GUI timer" re-designs the filter every few blocks; it may be refused while busy
        if ((pos / 97) % 7 == 0)
        {
            const double gain = 0.5 + 0.1 * redesigns;
            if (eq.setMagnitudeResponse ([gain] (double hz) { return hz < 2000.0 ? gain : 1.0; }))
                ++redesigns;
        }
    }
    OFX_CHECK (finite);
    OFX_CHECK (redesigns >= 3);
}
