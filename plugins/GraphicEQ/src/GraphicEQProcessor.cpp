#include "GraphicEQProcessor.h"

#include "GraphicEQEditor.h"
#include "GraphicEQPresets.h"
#include "GraphicEQStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::graphiceq
{
using namespace core;

namespace
{
    /** Softly limits the final output (bounded, transparent below +-16). */
    inline double bound (double x) noexcept
    {
        constexpr double knee = 16.0, span = 8.0;
        const double a = std::abs (x);
        if (a <= knee)
            return x;
        const double y = knee + span * std::tanh ((a - knee) / span);
        return x < 0.0 ? -y : y;
    }

    inline void flushDenormal (double& v) noexcept
    {
        if (std::abs (v) < 1.0e-30)
            v = 0.0;
    }

    inline void runSection (const Coeffs& c, double& z1, double& z2, double* x, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const double in = x[i];
            const double out = c.b0 * in + z1;
            z1 = c.b1 * in - c.a1 * out + z2;
            z2 = c.b2 * in - c.a2 * out;
            x[i] = out;
        }
        flushDenormal (z1);
        flushDenormal (z2);
    }

    juce::String formatHpf (float v)
    {
        return v <= kHpfMin + 0.5f ? juce::String ("Off") : formatFrequency (v);
    }

    juce::String formatLpf (float v)
    {
        return v >= kLpfMax - 50.0f ? juce::String ("Off") : formatFrequency (v);
    }

    float parseHpf (const juce::String& t)
    {
        return t.trim().equalsIgnoreCase ("off") ? kHpfMin : parseFrequency (t);
    }

    juce::String formatBandFrequency (float v)
    {
        return v < kFreqMin ? juce::String ("Auto") : formatFrequency (v);
    }

    float parseBandFrequency (const juce::String& t)
    {
        return t.trim().equalsIgnoreCase ("auto") ? kFreqAuto : parseFrequency (t);
    }

    juce::StringArray rangeNames()
    {
        juce::StringArray names;
        for (int r : kRangesDb)
            names.add (juce::String (r) + " dB");
        return names;
    }

    juce::StringArray countNames()
    {
        juce::StringArray names;
        for (int c : kCounts)
            names.add (juce::String (c));
        return names;
    }

    int countOf (float choice) noexcept
    {
        return kCounts[juce::jlimit (0, kNumCounts - 1, (int) std::lround (choice))];
    }

    float parseLpf (const juce::String& t)
    {
        return t.trim().equalsIgnoreCase ("off") ? kLpfMax : parseFrequency (t);
    }
} // namespace

juce::AudioProcessor::BusesProperties GraphicEQProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout GraphicEQProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    layout.add (makeChoice (ids::linkMode, "Link Mode", { "Linked", "L/R", "M/S" }, kLinked));
    layout.add (makeChoice (ids::range, "Range", rangeNames(), 0));
    layout.add (makeChoice (ids::qMode, "Q Mode", { "Constant Q", "Proportional Q" }, kProportionalQ));
    layout.add (makeFloat (ids::q, "Q", linearRange (1.0f, 10.0f, 0.1f), kQDefault, {}, 1));
    layout.add (makeFloat (ids::scale, "Scale", linearRange (-100.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    layout.add (makeFloat (ids::outGain, "Output Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeBool (ids::flatten, "Flatten", false));
    layout.add (makeFloat (ids::hpf, "High-pass", logRange (kHpfMin, kHpfMax), kHpfMin, {}, 0,
                           [] (float v, int) { return formatHpf (v); }, parseHpf));
    layout.add (makeFloat (ids::lpf, "Low-pass", logRange (kLpfMin, kLpfMax), kLpfMax, {}, 0,
                           [] (float v, int) { return formatLpf (v); }, parseLpf));

    for (int s = 0; s < kNumSets; ++s)
        for (int b = 0; b < kMaxBands; ++b)
        {
            const juce::String name = juce::String (s == 0 ? "Band " : "Band R ") + juce::String (b + 1) + " gain";
            layout.add (makeFloat (ids::band (b, s), name.toRawUTF8(), linearRange (-kBandLimit, kBandLimit, 0.1f), 0.0f,
                                   "dB", 1));
        }
    layout.add (makeChoice (ids::bands, "Bands", countNames(), kDefaultCountIndex));
    for (int b = 0; b < kMaxBands; ++b)
        layout.add (makeFloat (ids::freq (b), ("Band " + juce::String (b + 1) + " frequency").toRawUTF8(),
                               logRange (kFreqAuto, kFreqMax), kFreqAuto, {}, 0,
                               [] (float v, int) { return formatBandFrequency (v); }, parseBandFrequency));
    return layout;
}

GraphicEQProcessor::GraphicEQProcessor()
    : OfxProcessor (makeBuses(), "GraphicEQ", createLayout()),
      presets (apvts, "GraphicEQ", makeFactoryPresets())
{
    registerStrings();
    presets.setExcludedIds ({ "mono", "bypass", ids::flatten });

    for (int s = 0; s < kNumSets; ++s)
        for (int b = 0; b < kMaxBands; ++b)
        {
            bandPtr[s][b] = apvts.getRawParameterValue (ids::band (b, s));
            bandParam[s][b] = apvts.getParameter (ids::band (b, s));
        }
    for (int b = 0; b < kMaxBands; ++b)
        freqPtr[b] = apvts.getRawParameterValue (ids::freq (b));
    bandsPtr = apvts.getRawParameterValue (ids::bands);
    linkPtr = apvts.getRawParameterValue (ids::linkMode);
    rangePtr = apvts.getRawParameterValue (ids::range);
    qModePtr = apvts.getRawParameterValue (ids::qMode);
    qPtr = apvts.getRawParameterValue (ids::q);
    scalePtr = apvts.getRawParameterValue (ids::scale);
    outPtr = apvts.getRawParameterValue (ids::outGain);
    hpfPtr = apvts.getRawParameterValue (ids::hpf);
    lpfPtr = apvts.getRawParameterValue (ids::lpf);
    flattenParam = apvts.getParameter (ids::flatten);
    apvts.addParameterListener (ids::flatten, this);
}

GraphicEQProcessor::~GraphicEQProcessor()
{
    cancelPendingUpdate();
    apvts.removeParameterListener (ids::flatten, this);
}

juce::AudioProcessorEditor* GraphicEQProcessor::createEditor()
{
    return new GraphicEQEditor (*this);
}

void GraphicEQProcessor::readSettings (Settings& s) const noexcept
{
    for (int set = 0; set < kNumSets; ++set)
        for (int b = 0; b < kMaxBands; ++b)
            s.gain[set][b] = bandPtr[set][b]->load();
    s.bands = countOf (bandsPtr->load());
    for (int b = 0; b < kMaxBands; ++b)
        s.freq[b] = b < s.bands ? (float) resolveFrequency (freqPtr[b]->load(), s.bands, b) : 0.0f;
    s.link = juce::jlimit (0, 2, (int) std::lround (linkPtr->load()));
    s.rangeDb = kRangesDb[juce::jlimit (0, kNumRanges - 1, (int) std::lround (rangePtr->load()))];
    s.qMode = qModePtr->load() > 0.5f ? kProportionalQ : kConstantQ;
    s.q = juce::jlimit (1.0f, 10.0f, qPtr->load());
    s.scalePercent = scalePtr->load();
    s.outGainDb = outPtr->load();
    const float h = hpfPtr->load(), l = lpfPtr->load();
    s.hpf = h <= kHpfMin + 0.5f ? 0.0f : h;
    s.lpf = l >= kLpfMax - 50.0f ? 0.0f : l;
}

// ------------------------------------------------------------------------------------ flatten
void GraphicEQProcessor::parameterChanged (const juce::String& parameterId, float newValue)
{
    if (parameterId != ids::flatten || newValue < 0.5f || flattening)
        return;
    // Always later, never inside this notification: when the host itself sets the parameter, the VST3
    // wrapper does not report the changes made in here and the host would keep showing the old bands.
    triggerAsyncUpdate();
}

void GraphicEQProcessor::handleAsyncUpdate()
{
    flattenBands();
}

void GraphicEQProcessor::flattenBands()
{
    if (flattening)
        return;
    flattening = true;
    for (int s = 0; s < kNumSets; ++s)
        for (int b = 0; b < kMaxBands; ++b)
            if (std::abs (bandPtr[s][b]->load()) > 1.0e-6f)
                bandParam[s][b]->setValueNotifyingHost (bandParam[s][b]->convertTo0to1 (0.0f));
    if (flattenParam != nullptr && flattenParam->getValue() > 0.5f)
        flattenParam->setValueNotifyingHost (0.0f);
    flattening = false;
}

// ------------------------------------------------------------------------------------ band layout
void GraphicEQProcessor::resetFrequencies()
{
    for (int b = 0; b < kMaxBands; ++b)
        if (freqPtr[b]->load() >= kFreqMin)
            if (auto* p = apvts.getParameter (ids::freq (b)))
                p->setValueNotifyingHost (p->convertTo0to1 (kFreqAuto));
}

void GraphicEQProcessor::changeBandCount (int countIndex)
{
    countIndex = juce::jlimit (0, kNumCounts - 1, countIndex);
    const int count = kCounts[countIndex];
    Settings s;
    readSettings (s);
    if (count == s.bands)
        return;

    int order[kMaxBands]; // old bands by rising frequency: the user may have crossed them
    for (int b = 0; b < s.bands; ++b)
        order[b] = b;
    std::stable_sort (order, order + s.bands, [&s] (int a, int b) { return s.freq[a] < s.freq[b]; });

    resetFrequencies();
    if (auto* p = apvts.getParameter (ids::bands))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) countIndex));

    for (int set = 0; set < kNumSets; ++set)
        for (int b = 0; b < kMaxBands; ++b)
        {
            float g = 0.0f;
            if (b < count)
            {
                const double f = defaultFrequency (count, b);
                int hi = 0;
                while (hi < s.bands && s.freq[order[hi]] < f)
                    ++hi;
                const int lo = juce::jmax (0, hi - 1);
                hi = juce::jmin (hi, s.bands - 1);
                const double fl = s.freq[order[lo]], fh = s.freq[order[hi]];
                const double t = fh > fl ? std::log (f / fl) / std::log (fh / fl) : 0.0;
                const float gl = s.gain[set][order[lo]], gh = s.gain[set][order[hi]];
                g = gl + (gh - gl) * (float) juce::jlimit (0.0, 1.0, t);
            }
            if (std::abs (g - s.gain[set][b]) > 1.0e-6f)
                bandParam[set][b]->setValueNotifyingHost (bandParam[set][b]->convertTo0to1 (g));
        }
}

// ------------------------------------------------------------------------------------ DSP
void GraphicEQProcessor::resetState() noexcept
{
    for (auto& ch : st)
        for (auto& s : ch)
            s = {};
    for (auto& s : hpSt)
        s = {};
    for (auto& s : lpSt)
        s = {};
}

void GraphicEQProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    sampleRateValue.store (sampleRate);
    Settings s;
    readSettings (s);
    resetState();
    for (int set = 0; set < kNumSets; ++set)
        for (int b = 0; b < kMaxBands; ++b)
        {
            const double g = b < s.bands ? effectiveGainDb (s.gain[set][b], s.scalePercent, s.rangeDb) : 0.0;
            curDb[set][b] = g;
            lastDb[set][b] = 1.0e9; // force a design
            lastQ[set][b] = 0.0;
            active[set][b] = false;
        }
    updateLayout (s, true);
    hpCur = s.hpf > 0.0f ? std::log (s.hpf) : 0.0;
    lpCur = s.lpf > 0.0f ? std::log (s.lpf) : 0.0;
    hpOn = lpOn = false;
    hpDesigned = lpDesigned = -1.0;
    outGainCur = dsp::dbToGain (s.outGainDb);
    lastLink = -1;
}

void GraphicEQProcessor::updateLayout (const Settings& s, bool snap) noexcept
{
    const double qTarget = s.q * qScale (s.bands);
    curQ = snap || std::abs (qTarget - curQ) < 1.0e-4 ? qTarget : curQ + (qTarget - curQ) * 0.25;
    for (int b = 0; b < s.bands; ++b)
    {
        const double target = s.freq[b];
        double& hz = curHz[b];
        if (hz == target)
            continue;
        // a silent band jumps, a sounding one glides (on a log axis); bands beyond the count keep their
        // frequency while they fade out
        if (snap || hz <= 0.0 || ! (active[0][b] || active[1][b]) || std::abs (target / hz - 1.0) < 1.0e-4)
            hz = target;
        else
            hz *= std::pow (target / hz, 0.25);
    }
}

void GraphicEQProcessor::updateSet (int set, const Settings& s) noexcept
{
    for (int b = 0; b < kMaxBands; ++b)
    {
        const double target = b < s.bands ? effectiveGainDb (s.gain[set][b], s.scalePercent, s.rangeDb) : 0.0;
        double& cur = curDb[set][b];
        const double diff = target - cur;
        if (diff != 0.0)
            cur = std::abs (diff) < 1.0e-3 ? target : cur + diff * 0.25;

        if (cur == 0.0)
        {
            if (active[set][b])
            {
                active[set][b] = false;
                st[0][b] = {};
                st[1][b] = {};
            }
            lastDb[set][b] = 1.0e9;
            continue;
        }
        active[set][b] = true;
        const double q = bandQ (s.qMode, curQ, cur);
        if (cur != lastDb[set][b] || q != lastQ[set][b] || curHz[b] != lastHz[set][b])
        {
            coef[set][b] = peakingCoeffs (fs, curHz[b], q, cur);
            lastHz[set][b] = curHz[b];
            lastDb[set][b] = cur;
            lastQ[set][b] = q;
        }
    }
}

void GraphicEQProcessor::updateFilters (const Settings& s) noexcept
{
    const bool wantHp = s.hpf > 0.0f, wantLp = s.lpf > 0.0f;
    if (wantHp)
    {
        const double target = std::log ((double) s.hpf);
        if (! hpOn)
            hpCur = target;
        hpCur += (target - hpCur) * 0.25;
        if (std::abs (target - hpCur) < 1.0e-4)
            hpCur = target;
        if (hpCur != hpDesigned)
        {
            hpC = butterworth2 (fs, std::exp (hpCur), true);
            hpDesigned = hpCur;
        }
    }
    else if (hpOn)
        hpSt[0] = hpSt[1] = {};
    hpOn = wantHp;

    if (wantLp)
    {
        const double target = std::log ((double) s.lpf);
        if (! lpOn)
            lpCur = target;
        lpCur += (target - lpCur) * 0.25;
        if (std::abs (target - lpCur) < 1.0e-4)
            lpCur = target;
        if (lpCur != lpDesigned)
        {
            lpC = butterworth2 (fs, std::exp (lpCur), false);
            lpDesigned = lpCur;
        }
    }
    else if (lpOn)
        lpSt[0] = lpSt[1] = {};
    lpOn = wantLp;
}

void GraphicEQProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    Settings s;
    readSettings (s);
    const bool mono = isMonoOn();

    if (s.link != lastLink)
    {
        if (lastLink >= 0)
            for (auto& ch : st)
                for (auto& sec : ch)
                    sec = {};
        lastLink = s.link;
    }

    const double outTarget = dsp::dbToGain ((double) s.outGainDb);
    float inPeak[2] = { 0.0f, 0.0f }, outPeak[2] = { 0.0f, 0.0f };

    for (int pos = 0; pos < n; pos += kChunk)
    {
        const int m = std::min (kChunk, n - pos);

        updateLayout (s, false);
        updateSet (0, s);
        if (s.link != kLinked && ! mono)
            updateSet (1, s);
        updateFilters (s);

        double x[2][kChunk];
        for (int i = 0; i < m; ++i)
        {
            float xl = L[pos + i], xr = R[pos + i];
            if (! std::isfinite (xl))
                xl = 0.0f;
            if (! std::isfinite (xr))
                xr = 0.0f;
            inPeak[0] = std::max (inPeak[0], std::abs (xl));
            inPeak[1] = std::max (inPeak[1], std::abs (xr));
            if (mono)
                x[0][i] = x[1][i] = 0.5 * ((double) xl + (double) xr);
            else
            {
                x[0][i] = xl;
                x[1][i] = xr;
            }
        }
        const int channels = mono ? 1 : 2;

        // high-pass / low-pass (before the bands, in the L/R domain)
        for (int c = 0; c < channels; ++c)
        {
            if (hpOn)
                runSection (hpC, hpSt[c].z1, hpSt[c].z2, x[c], m);
            if (lpOn)
                runSection (lpC, lpSt[c].z1, lpSt[c].z2, x[c], m);
        }

        // bands
        bool anyActive0 = false, anyActive1 = false;
        for (int b = 0; b < kMaxBands; ++b)
        {
            anyActive0 = anyActive0 || active[0][b];
            anyActive1 = anyActive1 || active[1][b];
        }
        const bool midSide = s.link == kMidSide && ! mono && (anyActive0 || anyActive1);
        if (midSide)
            for (int i = 0; i < m; ++i)
            {
                const double mid = 0.5 * (x[0][i] + x[1][i]), side = 0.5 * (x[0][i] - x[1][i]);
                x[0][i] = mid;
                x[1][i] = side;
            }

        for (int b = 0; b < kMaxBands; ++b)
            for (int c = 0; c < channels; ++c)
            {
                const int set = (s.link == kLinked || mono) ? 0 : c;
                if (active[set][b])
                    runSection (coef[set][b], st[c][b].z1, st[c][b].z2, x[c], m);
            }

        if (midSide)
            for (int i = 0; i < m; ++i)
            {
                const double mid = x[0][i], side = x[1][i];
                x[0][i] = mid + side;
                x[1][i] = mid - side;
            }

        // output
        const double gStart = outGainCur;
        outGainCur += (outTarget - outGainCur) * 0.2;
        if (std::abs (outTarget - outGainCur) < 1.0e-9)
            outGainCur = outTarget;
        bool finite = true;
        float fl[kChunk], fr[kChunk];
        for (int i = 0; i < m; ++i)
        {
            const double g = gStart + (outGainCur - gStart) * (double) (i + 1) / m;
            double a = bound (x[0][i] * g);
            double bb = mono ? a : bound (x[1][i] * g);
            finite = finite && std::isfinite (a) && std::isfinite (bb);
            fl[i] = (float) a;
            fr[i] = (float) bb;
        }
        if (! finite)
        {
            resetState();
            for (int set = 0; set < kNumSets; ++set)
                for (int b = 0; b < kMaxBands; ++b)
                    active[set][b] = curDb[set][b] != 0.0;
            for (int i = 0; i < m; ++i)
                fl[i] = fr[i] = 0.0f;
        }
        for (int i = 0; i < m; ++i)
        {
            L[pos + i] = fl[i];
            R[pos + i] = fr[i];
            outPeak[0] = std::max (outPeak[0], std::abs (fl[i]));
            outPeak[1] = std::max (outPeak[1], std::abs (fr[i]));
        }
    }

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeak[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (inPeak[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (outPeak[1]));
}
} // namespace ofx::graphiceq
