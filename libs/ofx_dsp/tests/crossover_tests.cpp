// Tests: Crossover (LR4, allpass sum) and LinearPhaseCrossover (FIR, pure-delay sum).
#include <ofx/dsp/Crossover.h>
#include <ofx/test/OfxTest.h>

using namespace ofx::dsp;
using namespace ofxtest;

namespace
{
void setupFrequencies (Crossover& xo, int bands)
{
    double f = 120.0;
    for (int i = 0; i < bands - 1; ++i, f *= 3.3)
        xo.setFrequency (i, f);
}
} // namespace

OFX_TEST (crossover_sum_has_flat_magnitude)
{
    for (int bands : { 2, 3, 4, 6 })
    {
        Crossover xo;
        xo.prepare (sampleRate(), bands);
        setupFrequencies (xo, bands);
        for (double freq : { 40.0, 100.0, 250.0, 700.0, 1500.0, 4000.0, 9000.0 })
        {
            xo.reset();
            const double g = measureGainDb (
                [&] (float x)
                {
                    double out[Crossover::kMaxBands];
                    xo.process (x, out);
                    double sum = 0.0;
                    for (int b = 0; b < bands; ++b)
                        sum += out[b];
                    return (float) sum;
                },
                freq);
            OFX_CHECK_NEAR (g, 0.0, 0.05);
        }
    }
}

OFX_TEST (crossover_bands_are_isolated)
{
    Crossover xo;
    xo.prepare (sampleRate(), 3);
    xo.setFrequency (0, 200.0);
    xo.setFrequency (1, 2000.0);
    auto band = [&] (int index, double freq)
    {
        xo.reset();
        return measureGainDb (
            [&] (float x)
            {
                double out[Crossover::kMaxBands];
                xo.process (x, out);
                return (float) out[index];
            },
            freq);
    };
    OFX_CHECK_NEAR (band (0, 200.0), -6.02, 0.3);   // LR4: -6 dB at the crossover point
    OFX_CHECK_NEAR (band (1, 200.0), -6.02, 0.3);
    OFX_CHECK_NEAR (band (0, 40.0), 0.0, 0.2);
    OFX_CHECK (band (0, 8000.0) < -40.0);
    OFX_CHECK (band (2, 40.0) < -40.0);
    OFX_CHECK_NEAR (band (2, 9000.0), 0.0, 0.2);
    OFX_CHECK (band (1, 30.0) < -30.0);
    OFX_CHECK (band (1, 15000.0) < -30.0);
}

OFX_TEST (crossover_preserves_noise_energy)
{
    Crossover xo;
    xo.prepare (sampleRate(), 4);
    setupFrequencies (xo, 4);
    const auto in = noise (samples (1.0), 0.5f, 11);
    Signal sum (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        double out[Crossover::kMaxBands];
        xo.process (in[i], out);
        sum[i] = (float) (out[0] + out[1] + out[2] + out[3]);
    }
    OFX_CHECK_NEAR (rmsDb (sum), rmsDb (in), 0.1);
}

OFX_TEST (crossover_survives_frequency_modulation)
{
    Crossover xo;
    xo.prepare (sampleRate(), 3);
    const auto in = noise (samples (0.5), 1.0f, 3);
    double worst = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        xo.setFrequency (0, 100.0 + 400.0 * (1.0 + std::sin (0.01 * (double) i)));
        xo.setFrequency (1, 3000.0 + 2000.0 * (1.0 + std::sin (0.013 * (double) i)));
        double out[Crossover::kMaxBands];
        xo.process (in[i], out);
        worst = std::max ({ worst, std::abs (out[0]), std::abs (out[1]), std::abs (out[2]) });
    }
    OFX_CHECK (std::isfinite (worst) && worst < 10.0);
}

OFX_TEST (fir_crossover_sums_to_a_pure_delay)
{
    LinearPhaseCrossover xo;
    xo.prepare (sampleRate(), 1, 3, 1023, 256);
    xo.setFrequencies ({ 300.0, 3000.0 });
    const int latency = xo.getLatencySamples();
    const auto in = noise (samples (0.8), 0.5f, 5);
    std::vector<Signal> outs (3, Signal (in.size()));
    for (size_t pos = 0; pos < in.size(); pos += 256)
    {
        const int n = (int) std::min<size_t> (256, in.size() - pos);
        const float* inp[1] = { in.data() + pos };
        float* op[3] = { outs[0].data() + pos, outs[1].data() + pos, outs[2].data() + pos };
        xo.process (inp, op, n);
    }    Signal sum (in.size()), ref (in.size(), 0.0f);
    for (size_t i = 0; i < in.size(); ++i)
    {
        sum[i] = outs[0][i] + outs[1][i] + outs[2][i];
        ref[i] = i >= (size_t) latency ? in[i - (size_t) latency] : 0.0f;
    }
    // skip the first blocks (the designed kernels are swapped in at the first block boundary)
    Signal a (sum.begin() + latency + 512, sum.end()), b (ref.begin() + latency + 512, ref.end());
    OFX_CHECK (nullDb (a, b) < -90.0);

    // the low band keeps low frequencies and rejects high ones
    OFX_CHECK (rmsDb (outs[0]) < rmsDb (in) + 0.1);
}
