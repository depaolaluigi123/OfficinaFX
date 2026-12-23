// Tests: Fdn and Diffuser.
#include <ofx/dsp/Diffuser.h>
#include <ofx/dsp/Fdn.h>
#include <ofx/test/OfxTest.h>

using namespace ofx::dsp;
using namespace ofxtest;

namespace
{
Signal impulseResponse (Fdn& fdn, double seconds)
{
    const int n = samples (seconds);
    Signal out ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        double l, r;
        fdn.process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, l, r);
        out[(size_t) i] = (float) l;
    }
    return out;
}

/** RT60 estimated by Schroeder backward integration (slope between -5 and -25 dB). */
double measureRt60 (const Signal& ir)
{
    std::vector<double> edc (ir.size());
    double acc = 0.0;
    for (size_t i = ir.size(); i-- > 0;)
    {
        acc += (double) ir[i] * ir[i];
        edc[i] = acc;
    }
    const double total = edc[0];
    double t5 = -1.0, t25 = -1.0;
    for (size_t i = 0; i < ir.size(); ++i)
    {
        const double db = 10.0 * std::log10 (edc[i] / total + 1.0e-30);
        if (t5 < 0.0 && db <= -5.0)
            t5 = (double) i / sampleRate();
        if (t25 < 0.0 && db <= -25.0)
        {
            t25 = (double) i / sampleRate();
            break;
        }
    }
    return t25 < 0.0 ? -1.0 : 3.0 * (t25 - t5); // 20 dB of decay -> x3 for 60 dB
}
} // namespace

OFX_TEST (fdn_reverb_time_matches_the_setting)
{
    for (int lines : { 8, 16 })
        for (auto mixing : { Fdn::Mixing::Hadamard, Fdn::Mixing::Householder })
            for (double rt60 : { 1.0, 2.5 })
            {
                Fdn fdn;
                fdn.prepare (sampleRate(), lines);
                fdn.setMixing (mixing);
                fdn.setModulation (0.0, 0.0);
                fdn.setDecay (rt60, rt60, rt60);
                const auto ir = impulseResponse (fdn, rt60 * 1.6);
                OFX_CHECK (isBounded (ir, 4.0f));
                const double measured = measureRt60 (ir);
                OFX_CHECK (measured > 0.0);
                OFX_CHECK_NEAR (measured / rt60, 1.0, 0.25);
            }
}

OFX_TEST (fdn_frequency_dependent_decay)
{
    Fdn fdn;
    fdn.prepare (sampleRate(), 16);
    fdn.setModulation (0.0, 0.0);
    fdn.setDecay (3.0, 2.0, 0.4); // dark: the highs die much faster
    const auto ir = impulseResponse (fdn, 3.0);
    // energy of a high-passed vs low-passed copy of the late tail (1.0 - 2.0 s)
    double lo = 0.0, hi = 0.0, prev = 0.0;
    for (size_t i = (size_t) samples (1.0); i < (size_t) samples (2.0); ++i)
    {
        const double smooth = 0.9 * prev + 0.1 * ir[i];
        lo += smooth * smooth;
        const double detail = ir[i] - smooth;
        hi += detail * detail;
        prev = smooth;
    }
    OFX_CHECK (lo > 4.0 * hi);
}

OFX_TEST (fdn_freeze_holds_the_tail_and_stays_stable)
{
    Fdn fdn;
    fdn.prepare (sampleRate(), 16);
    fdn.setDecay (1.0, 1.0, 1.0);
    const auto burst = noise (samples (0.2), 0.5f, 6);
    double l, r;
    for (float x : burst)
        fdn.process (x, x, l, r);
    fdn.setFreeze (true);
    auto energy = [&] (double seconds)
    {
        double e = 0.0;
        for (int i = 0; i < samples (seconds); ++i)
        {
            fdn.process (0.5, 0.5, l, r); // input is ignored while frozen
            e += l * l + r * r;
            OFX_CHECK (std::isfinite (l) && std::abs (l) < 8.0);
        }
        return e;
    };
    energy (0.5);
    const double early = energy (1.0), late = energy (3.0) / 3.0;
    OFX_CHECK (late > 0.5 * early);   // not decaying (RT60 was 1 s)
    OFX_CHECK (late < 3.0 * early);   // not growing either
}

OFX_TEST (fdn_is_robust)
{
    Fdn fdn;
    fdn.prepare (sampleRate(), 16);
    std::mt19937 rng (8);
    std::uniform_real_distribution<double> u (0.0, 1.0);
    bool ok = true;
    for (int b = 0; b < 200 && ok; ++b)
    {
        fdn.setSize (0.2 + 1.8 * u (rng));
        fdn.setDecay (0.1 + 5.0 * u (rng), 0.1 + 5.0 * u (rng), 0.1 + 5.0 * u (rng));
        fdn.setModulation (6.0 * u (rng), 3.0 * u (rng));
        fdn.setFreeze (u (rng) < 0.1);
        fdn.setMixing (u (rng) < 0.5 ? Fdn::Mixing::Hadamard : Fdn::Mixing::Householder);
        for (int i = 0; i < 400; ++i)
        {
            const double x = i == 0 ? 1.0 : 0.3 * (u (rng) - 0.5);
            double l, r;
            fdn.process (x, -x, l, r);
            ok = ok && std::isfinite (l) && std::isfinite (r) && std::abs (l) < 50.0;
        }
    }
    OFX_CHECK (ok);
}

OFX_TEST (diffuser_is_allpass)
{
    Diffuser d;
    d.prepare (sampleRate(), 6);
    d.setGain (0.6);
    // impulse response energy equals 1 (Parseval) and the response is spread out in time
    double energy = 0.0;
    int nonZero = 0;
    for (int i = 0; i < samples (1.0); ++i)
    {
        const double y = d.process (i == 0 ? 1.0 : 0.0);
        energy += y * y;
        nonZero += std::abs (y) > 1.0e-4 ? 1 : 0;
    }
    OFX_CHECK_NEAR (energy, 1.0, 0.02);
    OFX_CHECK (nonZero > 100);

    // long-term RMS of noise is preserved
    Diffuser e;
    e.prepare (sampleRate(), 8);
    const auto in = noise (samples (1.0), 0.5f, 9);
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        out[i] = (float) e.process (in[i]);
    const size_t from = (size_t) samples (0.3); // energy still stored in the delay lines at the end is excluded
    OFX_CHECK_NEAR (rmsDb (out, from, out.size() - from), rmsDb (in, from, in.size() - from), 0.3);

    // size change keeps it finite
    for (double s : { 0.3, 1.0, 2.0, 0.5 })
    {
        e.setSize (s);
        for (int i = 0; i < 2000; ++i)
            OFX_CHECK (std::isfinite (e.process (0.1)));
    }
}
