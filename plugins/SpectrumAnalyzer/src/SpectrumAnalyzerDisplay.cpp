#include "SpectrumAnalyzerDisplay.h"

#include <ofx/dsp/Math.h>

#include <cmath>

namespace ofx::spectrumanalyzer
{
double weightingDb (int weighting, double f)
{
    f = std::max (f, 1.0);
    const double f2 = f * f;
    switch (weighting)
    {
        case kWeightA:
        {
            const double ra = 12194.0 * 12194.0 * f2 * f2
                              / ((f2 + 20.6 * 20.6) * std::sqrt ((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
            return 20.0 * std::log10 (ra) + 2.0;
        }
        case kWeightC:
        {
            const double rc = 12194.0 * 12194.0 * f2 / ((f2 + 20.6 * 20.6) * (f2 + 12194.0 * 12194.0));
            return 20.0 * std::log10 (rc) + 0.06;
        }
        case kWeightPink: return 3.0103 * std::log2 (f / 1000.0);
        default: return 0.0;
    }
}

void buildDisplay (const std::vector<float>& dbIn, double fs, int bandMode, int weighting, std::vector<float>& out,
                   std::vector<double>& scratch)
{
    const int n = (int) dbIn.size();
    out.resize ((size_t) n);
    if (n < 2)
        return;
    const double df = fs / (2.0 * (n - 1));
    if (weighting == kWeightFlat && bandMode == kBandsFft)
    {
        out = dbIn;
        return;
    }
    scratch.resize ((size_t) n);
    for (int k = 0; k < n; ++k)
        scratch[(size_t) k] = (double) dbIn[(size_t) k] + (weighting == kWeightFlat ? 0.0 : weightingDb (weighting, std::max (k * df, 1.0)));
    if (bandMode == kBandsFft)
    {
        for (int k = 0; k < n; ++k)
            out[(size_t) k] = (float) scratch[(size_t) k];
        return;
    }
    const int bpo = bandMode == kBandsOct1 ? 1 : bandMode == kBandsOct3 ? 3 : 6;
    const double half = std::pow (2.0, 0.5 / bpo);
    // walk through the bins; accumulate power until the band edge is passed
    int k = 1;
    out[0] = (float) scratch[0];
    while (k < n)
    {
        const double f = k * df;
        const int b = (int) std::lround (bpo * std::log2 (f / 1000.0));
        const double centre = 1000.0 * std::pow (2.0, (double) b / bpo);
        const double hi = centre * half;
        int end = k;
        double power = 0.0;
        while (end < n && end * df < hi)
        {
            power += std::pow (10.0, scratch[(size_t) end] * 0.1);
            ++end;
        }
        if (end == k) // band narrower than one bin: take the bin itself
        {
            power = std::pow (10.0, scratch[(size_t) k] * 0.1);
            end = k + 1;
        }
        const float v = (float) (power < 1.0e-20 ? -200.0 : 10.0 * std::log10 (power));
        for (int j = k; j < end; ++j)
            out[(size_t) j] = v;
        k = end;
    }
}

void computePositions (const dsp::SpectrumAnalyser& l, const dsp::SpectrumAnalyser& r, std::vector<BandPosition>& out)
{
    out.clear();
    const auto& dl = l.getSpectrumDb();
    const auto& dr = r.getSpectrumDb();
    if (dl.size() < 3 || dl.size() != dr.size())
        return;
    const double fs = l.getSampleRate();
    const double df = fs / l.getFftSize();
    const int n = (int) dl.size();
    const double half = std::pow (2.0, 1.0 / 6.0);
    for (int b = -15; b <= 13; ++b) // 1000 * 2^(b/3): 31 Hz .. 20 kHz
    {
        const double c = 1000.0 * std::pow (2.0, b / 3.0);
        if (c * half >= fs * 0.5)
            break;
        const int lo = std::max (1, (int) std::ceil (c / half / df)), hi = std::min (n - 1, (int) std::ceil (c * half / df));
        double pl = 0.0, pr = 0.0;
        for (int k = lo; k < hi; ++k)
        {
            pl += std::pow (10.0, dl[(size_t) k] * 0.1);
            pr += std::pow (10.0, dr[(size_t) k] * 0.1);
        }
        if (hi <= lo) // narrow band: nearest bin
        {
            const int k = std::clamp ((int) std::lround (c / df), 1, n - 1);
            pl = std::pow (10.0, dl[(size_t) k] * 0.1);
            pr = std::pow (10.0, dr[(size_t) k] * 0.1);
        }
        BandPosition p;
        p.hz = (float) c;
        p.levelDb = (float) (pl + pr < 1.0e-20 ? -200.0 : 10.0 * std::log10 (pl + pr));
        p.position = (float) (pl + pr < 1.0e-20 ? 0.0 : (pr - pl) / (pr + pl));
        out.push_back (p);
    }
}
} // namespace ofx::spectrumanalyzer
