#include "PhaseAlignProcessor.h"

#include "PhaseAlignEditor.h"
#include "PhaseAlignIds.h"
#include "PhaseAlignPresets.h"
#include "PhaseAlignStrings.h"

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/Math.h>

namespace ofx::phasealign
{
using namespace core;

juce::AudioProcessor::BusesProperties PhaseAlignProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhaseAlignProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Align", "Sub/Top" }, kAlign));
    l.add (makeChoice (ids::monitor, "Monitor", { "A", "B", "Sum", "Difference" }, kMonSum));
    l.add (makeBool (ids::capture, "Capture", false));

    struct P { const char *flip, *gain, *delay, *t1, *f1, *q1, *t2, *f2, *q2; const char* tag; };
    const P ps[2] = { { ids::aPhaseFlip, ids::aGain, ids::aDelay, ids::aApType1, ids::aApFreq1, ids::aApQ1, ids::aApType2, ids::aApFreq2, ids::aApQ2, "A" },
                      { ids::bPhaseFlip, ids::bGain, ids::bDelay, ids::bApType1, ids::bApFreq1, ids::bApQ1, ids::bApType2, ids::bApFreq2, ids::bApQ2, "B" } };
    static juce::String names[2][9];
    for (int k = 0; k < 2; ++k)
    {
        const juce::String t (ps[k].tag);
        names[k][0] = t + " Phase flip"; names[k][1] = t + " Gain"; names[k][2] = t + " Delay";
        names[k][3] = t + " Allpass 1 type"; names[k][4] = t + " Allpass 1 freq"; names[k][5] = t + " Allpass 1 Q";
        names[k][6] = t + " Allpass 2 type"; names[k][7] = t + " Allpass 2 freq"; names[k][8] = t + " Allpass 2 Q";
        l.add (makeBool (ps[k].flip, names[k][0].toRawUTF8(), false));
        l.add (makeFloat (ps[k].gain, names[k][1].toRawUTF8(), linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
        l.add (makeFloat (ps[k].delay, names[k][2].toRawUTF8(), linearRange (-10.0f, 50.0f, 0.01f), 0.0f, "ms", 2));
        const juce::StringArray types { "Off", "1st order", "2nd order", "Shelf" };
        const char* ty[2] = { ps[k].t1, ps[k].t2 };
        const char* fr[2] = { ps[k].f1, ps[k].f2 };
        const char* qq[2] = { ps[k].q1, ps[k].q2 };
        for (int s = 0; s < 2; ++s)
        {
            l.add (makeChoice (ty[s], names[k][3 + 3 * s].toRawUTF8(), types, kApOff));
            l.add (makeFloat (fr[s], names[k][4 + 3 * s].toRawUTF8(), logRange (20.0f, 20000.0f), s == 0 ? 200.0f : 1000.0f, "Hz", 0,
                              [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& typed) { return parseFrequency (typed); }));
            l.add (makeFloat (qq[s], names[k][5 + 3 * s].toRawUTF8(), linearRange (0.3f, 8.0f, 0.01f), 0.71f, "", 2));
        }
    }
    l.add (makeFloat (ids::xover, "Crossover", logRange (40.0f, 200.0f), 100.0f, "Hz", 0,
                      [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeBool (ids::subLink, "Link L/R", true));
    l.add (makeBool (ids::subPhaseL, "Sub phase L", false));
    l.add (makeFloat (ids::subDelayL, "Sub delay L", linearRange (0.0f, 20.0f, 0.01f), 0.0f, "ms", 2));
    l.add (makeFloat (ids::subGainL, "Sub gain L", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::subPhaseR, "Sub phase R", false));
    l.add (makeFloat (ids::subDelayR, "Sub delay R", linearRange (0.0f, 20.0f, 0.01f), 0.0f, "ms", 2));
    l.add (makeFloat (ids::subGainR, "Sub gain R", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::soloTops, "Solo tops", false));
    l.add (makeBool (ids::soloSubs, "Solo subs", false));
    return l;
}

PhaseAlignProcessor::PhaseAlignProcessor()
    : OfxProcessor (makeBuses(), "PhaseAlign", createLayout()),
      presets (apvts, "PhaseAlign", makeFactoryPresets())
{
    registerStrings();
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    modeParam = P (ids::mode);
    monitorParam = P (ids::monitor);
    captureParam = P (ids::capture);
    xoverParam = P (ids::xover);
    linkParam = P (ids::subLink);
    soloTopsParam = P (ids::soloTops);
    soloSubsParam = P (ids::soloSubs);
    path[0] = { P (ids::aPhaseFlip), P (ids::aGain), P (ids::aDelay), { P (ids::aApType1), P (ids::aApType2) },
                { P (ids::aApFreq1), P (ids::aApFreq2) }, { P (ids::aApQ1), P (ids::aApQ2) } };
    path[1] = { P (ids::bPhaseFlip), P (ids::bGain), P (ids::bDelay), { P (ids::bApType1), P (ids::bApType2) },
                { P (ids::bApFreq1), P (ids::bApFreq2) }, { P (ids::bApQ1), P (ids::bApQ2) } };
    subPhase[0] = P (ids::subPhaseL); subPhase[1] = P (ids::subPhaseR);
    subDelay[0] = P (ids::subDelayL); subDelay[1] = P (ids::subDelayR);
    subGain[0] = P (ids::subGainL); subGain[1] = P (ids::subGainR);
}

juce::AudioProcessorEditor* PhaseAlignProcessor::createEditor() { return new PhaseAlignEditor (*this); }

void PhaseAlignProcessor::Delay::prepare (int maxSamples)
{
    int n = 16;
    while (n < maxSamples + 2)
        n <<= 1;
    buf.assign ((size_t) n, 0.0f);
    mask = n - 1;
    pos = 0;
}
void PhaseAlignProcessor::Delay::clear()
{
    std::fill (buf.begin(), buf.end(), 0.0f);
    pos = 0;
}
void PhaseAlignProcessor::Allpass1::set (double sr, double f) noexcept
{
    f = std::clamp (f, 5.0, 0.45 * sr);
    const double t = std::tan (dsp::kPi * f / sr);
    a = (t - 1.0) / (t + 1.0);
}

void PhaseAlignProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    sampleRateHz.store (sampleRate);
    const int maxDelay = (int) std::ceil (0.062 * fs);
    for (auto& p : delays)
        for (auto& d : p)
            d.prepare (maxDelay);
    for (auto& d : subDelays)
        d.prepare (maxDelay);
    for (auto& a : sections)
        for (auto& b : a)
            for (auto& s : b)
                s.reset();
    for (auto& a : secCache)
        for (auto& c : a)
            c = {};
    for (int p = 0; p < 2; ++p)
        for (int c = 0; c < 2; ++c)
        {
            lo[p][c].reset();
            hi[p][c].reset();
        }
    xoverCache = -1.0f;
    capLen = (int) std::lround (2.0 * fs);
    capA.assign ((size_t) capLen, 0.0f);
    capB.assign ((size_t) capLen, 0.0f);
    capPos = 0;
    captureReady.store (false);
    lastCapture = false;
}

void PhaseAlignProcessor::setSection (Section& s, int type, double f, double q) const noexcept
{
    switch (type)
    {
        case kAp1st: s.p1.set (fs, f); break;
        case kApShelf:
        {
            const double r = 1.0 + q;
            s.p1.set (fs, f / r);
            s.p2.set (fs, f * r);
            break;
        }
        case kAp2nd:
        {
            const double ff = std::clamp (f, 5.0, 0.45 * fs);
            const double w = dsp::kTwoPi * ff / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
            const double a0 = 1.0 + al;
            dsp::BiquadCoeffs k;
            k.b0 = (1.0 - al) / a0; k.b1 = -2.0 * c / a0; k.b2 = (1.0 + al) / a0;
            k.a1 = -2.0 * c / a0; k.a2 = (1.0 - al) / a0;
            s.bq.setCoeffs (k);
            break;
        }
        default: break;
    }
}

void PhaseAlignProcessor::captureWrite (const float* a, const float* b, int n) noexcept
{
    const bool want = captureParam->load() > 0.5f;
    if (want && ! lastCapture)
    {
        capPos = 0;
        captureReady.store (false, std::memory_order_release);
    }
    lastCapture = want;
    if (! want || captureReady.load (std::memory_order_acquire) || capLen == 0)
        return;
    for (int i = 0; i < n && capPos < capLen; ++i, ++capPos)
    {
        capA[(size_t) capPos] = a[i];
        capB[(size_t) capPos] = b[i];
    }
    if (capPos >= capLen)
        captureReady.store (true, std::memory_order_release);
}

void PhaseAlignProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;
    const bool sc = isSidechainConnected() && buffer.getNumChannels() >= 4;
    float* ch0 = buffer.getWritePointer (0);
    float* ch1 = buffer.getWritePointer (1);
    const float* s0 = sc ? buffer.getReadPointer (2) : nullptr;
    const float* s1 = sc ? buffer.getReadPointer (3) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        if (! std::isfinite (ch0[i])) ch0[i] = 0.0f;
        if (! std::isfinite (ch1[i])) ch1[i] = 0.0f;
    }

    const bool mono = isMonoOn();
    const int maxD = (int) std::ceil (0.062 * fs);

    if ((int) modeParam->load() == kAlign)
    {
        // capture of the raw inputs (A = main, B = sidechain or right channel)
        {
            float tmpA[256], tmpB[256];
            for (int pos = 0; pos < n; pos += 256)
            {
                const int c = std::min (256, n - pos);
                for (int i = 0; i < c; ++i)
                {
                    const float sa = sc ? 0.5f * (ch0[pos + i] + ch1[pos + i]) : ch0[pos + i];
                    const float sb = sc ? 0.5f * ((std::isfinite (s0[pos + i]) ? s0[pos + i] : 0.0f) + (std::isfinite (s1[pos + i]) ? s1[pos + i] : 0.0f)) : ch1[pos + i];
                    tmpA[i] = sa;
                    tmpB[i] = sb;
                }
                captureWrite (tmpA, tmpB, c);
            }
        }
        // section updates
        for (int p = 0; p < 2; ++p)
            for (int s = 0; s < 2; ++s)
            {
                const int type = (int) path[(size_t) p].type[s]->load();
                const float f = path[(size_t) p].freq[s]->load(), q = path[(size_t) p].q[s]->load();
                auto& c = secCache[p][s];
                if (c.type != type || c.f != f || c.q != q)
                {
                    c = { type, f, q };
                    for (int lane = 0; lane < 2; ++lane)
                        setSection (sections[p][lane][s], type, f, q);
                }
            }
        const double dA = path[0].delay->load(), dB = path[1].delay->load();
        const double offset = std::max (0.0, -std::min (dA, dB));
        const int nd[2] = { std::clamp ((int) std::lround ((dA + offset) * 0.001 * fs), 0, maxD),
                            std::clamp ((int) std::lround ((dB + offset) * 0.001 * fs), 0, maxD) };
        double g[2], pol[2];
        for (int p = 0; p < 2; ++p)
        {
            g[p] = dsp::dbToGain (path[(size_t) p].gain->load());
            pol[p] = path[(size_t) p].flip->load() > 0.5f ? -1.0 : 1.0;
        }
        const int mon = (int) monitorParam->load();
        const int lanes = sc ? 2 : 1;
        for (int i = 0; i < n; ++i)
        {
            double out[2] = { 0.0, 0.0 };
            for (int lane = 0; lane < lanes; ++lane)
            {
                double in[2];
                in[0] = lane == 0 ? ch0[i] : ch1[i];
                in[1] = sc ? (lane == 0 ? s0[i] : s1[i]) : ch1[i];
                if (! std::isfinite (in[1])) in[1] = 0.0;
                double y[2];
                for (int p = 0; p < 2; ++p)
                {
                    double v = in[p] * g[p] * pol[p];
                    for (int s = 0; s < 2; ++s)
                    {
                        auto& sec = sections[p][lane][s];
                        switch (secCache[p][s].type)
                        {
                            case kAp1st: v = sec.p1.process (v); break;
                            case kApShelf: v = sec.p2.process (sec.p1.process (v)); break;
                            case kAp2nd: v = sec.bq.process (v); break;
                            default: break;
                        }
                    }
                    y[p] = delays[p][lane].process ((float) v, nd[p]);
                }
                switch (mon)
                {
                    case kMonA: out[lane] = y[0]; break;
                    case kMonB: out[lane] = y[1]; break;
                    case kMonSum: out[lane] = 0.5 * (y[0] + y[1]); break;
                    default: out[lane] = 0.5 * (y[0] - y[1]); break;
                }
            }
            if (! sc)
                out[1] = out[0];
            float o0 = (float) out[0], o1 = (float) out[1];
            if (mono)
                o0 = o1 = 0.5f * (o0 + o1);
            ch0[i] = o0;
            ch1[i] = o1;
        }
    }
    else
    {
        const float xo = xoverParam->load();
        if (xo != xoverCache)
        {
            xoverCache = xo;
            const auto cl = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, xo, 0.70710678);
            const auto ch = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, xo, 0.70710678);
            for (int s = 0; s < 2; ++s)
                for (int c = 0; c < 2; ++c)
                {
                    lo[s][c].setCoeffs (cl);
                    hi[s][c].setCoeffs (ch);
                }
        }
        const bool link = linkParam->load() > 0.5f;
        double g[2], pol[2];
        int nd[2];
        for (int c = 0; c < 2; ++c)
        {
            const int k = (link ? 0 : c);
            g[c] = dsp::dbToGain (subGain[k]->load());
            pol[c] = subPhase[k]->load() > 0.5f ? -1.0 : 1.0;
            nd[c] = std::clamp ((int) std::lround (subDelay[k]->load() * 0.001 * fs), 0, maxD);
        }
        const bool soloT = soloTopsParam->load() > 0.5f, soloS = soloSubsParam->load() > 0.5f;
        const bool onlyTops = soloT && ! soloS, onlySubs = soloS && ! soloT;
        float* chs[2] = { ch0, ch1 };
        for (int i = 0; i < n; ++i)
        {
            float o[2];
            for (int c = 0; c < 2; ++c)
            {
                const double x = chs[c][i];
                const double l = lo[1][c].process (lo[0][c].process (x));
                const double h = hi[1][c].process (hi[0][c].process (x));
                const double sub = subDelays[c].process ((float) (l * g[c] * pol[c]), nd[c]);
                o[c] = onlyTops ? (float) h : onlySubs ? (float) sub : (float) (h + sub);
            }
            if (mono)
                o[0] = o[1] = 0.5f * (o[0] + o[1]);
            ch0[i] = o[0];
            ch1[i] = o[1];
        }
    }
    // keep outputs bounded
    for (int i = 0; i < n; ++i)
    {
        ch0[i] = std::clamp (ch0[i], -32.0f, 32.0f);
        ch1[i] = std::clamp (ch1[i], -32.0f, 32.0f);
    }
}

CaptureResult PhaseAlignProcessor::computeCapture()
{
    CaptureResult r;
    if (! isCaptureReady() || capLen == 0)
        return r;
    int order = 1;
    while ((1 << order) < 2 * capLen)
        ++order;
    const int M = 1 << order;
    dsp::Fft fft;
    fft.setOrder (order);
    std::vector<dsp::Cpx> X ((size_t) M), Y ((size_t) M);
    double ea = 0.0, eb = 0.0;
    for (int i = 0; i < capLen; ++i)
    {
        X[(size_t) i] = { (double) capA[(size_t) i], 0.0 };
        Y[(size_t) i] = { (double) capB[(size_t) i], 0.0 };
        ea += (double) capA[(size_t) i] * capA[(size_t) i];
        eb += (double) capB[(size_t) i] * capB[(size_t) i];
    }
    if (ea < 1.0e-12 || eb < 1.0e-12)
        return r;
    fft.forward (X.data());
    fft.forward (Y.data());
    for (int k = 0; k < M; ++k)
        X[(size_t) k] = dsp::conj (X[(size_t) k]) * Y[(size_t) k];
    fft.inverse (X.data());
    // r[k] = sum a[n] b[n+k]; negative lags wrap to M + k
    const int maxLag = (int) std::lround (0.050 * fs), minLag = -(int) std::lround (0.010 * fs);
    double best = 0.0;
    int bestLag = 0;
    for (int k = minLag; k <= maxLag; ++k)
    {
        const double v = X[(size_t) (k >= 0 ? k : M + k)].re;
        if (std::abs (v) > std::abs (best))
        {
            best = v;
            bestLag = k;
        }
    }
    r.valid = true;
    r.lagSamples = bestLag;
    r.lagMs = 1000.0 * bestLag / fs;
    r.correlation = best / std::sqrt (ea * eb);
    r.inverted = best < 0.0;

    // overlay: 2048 samples around the loudest part of A (first half), decimated by 4
    int start = 0;
    float mx = 0.0f;
    for (int i = 0; i < capLen / 2; ++i)
        if (std::abs (capA[(size_t) i]) > mx)
        {
            mx = std::abs (capA[(size_t) i]);
            start = i;
        }
    start = std::clamp (start - 512, 0, capLen - 4096 - 1);
    for (int i = 0; i < 512; ++i)
    {
        const int a = start + i * 4;
        const int bA = std::clamp (a + bestLag, 0, capLen - 1);
        r.overlayA.push_back (capA[(size_t) a]);
        r.overlayB.push_back (capB[(size_t) a]);
        r.overlayBAligned.push_back (capB[(size_t) bA] * (r.inverted ? -1.0f : 1.0f));
    }
    return r;
}
} // namespace ofx::phasealign
