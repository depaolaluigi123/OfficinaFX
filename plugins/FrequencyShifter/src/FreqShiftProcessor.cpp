#include "FreqShiftProcessor.h"

#include "FreqShiftCommon.h"
#include "FreqShiftEditor.h"
#include "FreqShiftPresets.h"
#include "FreqShiftStrings.h"

#include <ofx/dsp/Math.h>
#include <ofx/dsp/TempoSync.h>

#include <algorithm>
#include <cmath>

namespace ofx::fshift
{
using namespace core;

namespace
{
    constexpr double kLimit = 32.0;          // output clamp
    constexpr double kFeedbackMax = 0.95;
    constexpr double kDcBlockHz = 10.0;
    constexpr double kSmoothMs = 20.0;
    constexpr double kDelayGlideMs = 100.0;
    constexpr double kWaveFadeMs = 10.0;

    /** Range of `frequency`: f = sign * 5000 * |2n - 1|^3, so the middle of the knob is fine for small shifts. */
    juce::NormalisableRange<float> frequencyRange()
    {
        return { -kFrequencyMax, kFrequencyMax,
                 [] (float, float, float n)
                 {
                     const float u = 2.0f * juce::jlimit (0.0f, 1.0f, n) - 1.0f;
                     return kFrequencyMax * (u < 0.0f ? -1.0f : 1.0f) * u * u * std::abs (u);
                 },
                 [] (float, float, float v)
                 {
                     const float a = std::cbrt (std::abs (juce::jlimit (-kFrequencyMax, kFrequencyMax, v)) / kFrequencyMax);
                     return 0.5f + 0.5f * (v < 0.0f ? -a : a);
                 },
                 [] (float, float, float v) { return juce::jlimit (-kFrequencyMax, kFrequencyMax, v); } };
    }

    juce::String formatFine (float hz)
    {
        return (hz < -0.0049f ? "-" : hz > 0.0049f ? "+" : "") + juce::String (std::abs (hz), 2);
    }
} // namespace

juce::AudioProcessor::BusesProperties FrequencyShifterProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout FrequencyShifterProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Shift", "Ring" }, kShift));
    l.add (makeFloat (ids::frequency, "Frequency", frequencyRange(), 50.0f, "Hz", 1,
                      [] (float v, int) { return formatSignedFrequency (v); },
                      [] (const juce::String& t) { return juce::jlimit (-kFrequencyMax, kFrequencyMax, parseSignedFrequency (t)); }));
    l.add (makeFloat (ids::fine, "Fine", linearRange (-kFineMax, kFineMax, 0.01f), 0.0f, "Hz", 2,
                      [] (float v, int) { return formatFine (v); },
                      [] (const juce::String& t) { return juce::jlimit (-kFineMax, kFineMax, t.getFloatValue()); }));
    l.add (makeFloat (ids::spread, "Spread", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::feedback, "Feedback", linearRange (0.0f, 95.0f, 0.1f), 0.0f, "%", 0));
    l.add (makeFloat (ids::delayTime, "Delay time", juce::NormalisableRange<float> (0.0f, kDelayMaxMs, 0.0f, 0.5f), 0.0f,
                      {}, 1, [] (float v, int) { return formatMilliseconds (v); }, [] (const juce::String& t) { return parseMilliseconds (t); }));
    l.add (makeBool (ids::sync, "Sync", false));
    l.add (makeChoice (ids::division, "Division", divisionChoices(), kDefaultDivision));
    l.add (makeFloat (ids::lfoRate, "LFO rate", logRange (0.01f, 20.0f), 0.5f, {}, 2,
                      [] (float v, int) { return juce::String (v, v < 1.0f ? 2 : 1) + " Hz"; },
                      [] (const juce::String& t) { return juce::jlimit (0.01f, 20.0f, t.getFloatValue()); }));
    l.add (makeFloat (ids::lfoDepth, "LFO depth", juce::NormalisableRange<float> (0.0f, 1000.0f, 0.0f, 0.4f), 0.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeChoice (ids::waveform, "Waveform", { "Sine", "Triangle", "Square" }, kSine));
    l.add (makeFloat (ids::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

FrequencyShifterProcessor::FrequencyShifterProcessor()
    : OfxProcessor (makeBuses(), "FrequencyShifter", createLayout()),
      presets (apvts, "FrequencyShifter", makeFactoryPresets())
{
    registerStrings();
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pMode = get (ids::mode);
    pFreq = get (ids::frequency);
    pFine = get (ids::fine);
    pSpread = get (ids::spread);
    pFeedback = get (ids::feedback);
    pDelay = get (ids::delayTime);
    pSync = get (ids::sync);
    pDivision = get (ids::division);
    pLfoRate = get (ids::lfoRate);
    pLfoDepth = get (ids::lfoDepth);
    pWaveform = get (ids::waveform);
    pMix = get (ids::mix);
    pOutGain = get (ids::outGain);
}

juce::AudioProcessorEditor* FrequencyShifterProcessor::createEditor()
{
    return new FrequencyShifterEditor (*this);
}

// ------------------------------------------------------------------------------------------ prepare
void FrequencyShifterProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    fs2 = 2.0 * sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);

    os.prepare (maxBlock, 1);
    latency = juce::jlimit (0, 1000, os.getLatencySamples());

    ringSize = juce::nextPowerOfTwo (maxBlock + latency + 16);
    ringMask = ringSize - 1;
    ringPos = 0;
    for (int k = 0; k < 2; ++k)
    {
        ring[k].assign ((size_t) ringSize, 0.0);
        xin[k].assign ((size_t) maxBlock, 0.0);
        wet[k].assign ((size_t) maxBlock, 0.0);
        fCtl[k].assign ((size_t) maxBlock, 0.0);
        chan[k].hilbert.prepare (fs2);
        chan[k].delay.prepare ((int) std::ceil (kSyncDelayMaxMs * 0.001 * fs2) + 4);
        chan[k].delay.setInterpolation (dsp::FractionalDelay::Interpolation::Hermite);
    }
    fbCtl.assign ((size_t) maxBlock, 0.0);
    dlyCtl.assign ((size_t) maxBlock, 1.0);
    modeCtl.assign ((size_t) maxBlock, 0.0);
    wfCtl.assign ((size_t) maxBlock, 1.0);
    eBuf.setSize (2, maxBlock);
    eBuf.clear();

    for (auto* s : { &sFreq, &sSpread, &sFeedback, &sDepth, &sMode, &sMix, &sGain })
        s->prepare (fs, kSmoothMs);
    sDelay.prepare (fs, kDelayGlideMs);
    sWave.prepare (fs, kWaveFadeMs);
    lfo.prepare (fs);
    lfo.setShape (dsp::LfoShape::Sine);

    readParams (120.0);
    sFreq.setCurrent (sFreq.getTarget());
    sSpread.setCurrent (sSpread.getTarget());
    sFeedback.setCurrent (sFeedback.getTarget());
    sDelay.setCurrent (sDelay.getTarget());
    sDepth.setCurrent (sDepth.getTarget());
    sMode.setCurrent (sMode.getTarget());
    sMix.setCurrent (sMix.getTarget());
    sGain.setCurrent (sGain.getTarget());
    wfCur = wfPrev = std::clamp ((int) std::lround ((double) pWaveform->load()), 0, (int) kNumWaveforms - 1);
    sWave.setCurrent (1.0);
    lfo.reset();

    monoState = isMonoOn();
    nProc = monoState ? 1 : 2;
    resetAll();
    setLatencySamples (latency);
}

void FrequencyShifterProcessor::onHostReset() noexcept
{
    resetAll();
    for (auto& r : ring)
        std::fill (r.begin(), r.end(), 0.0);
    ringPos = 0;
}

void FrequencyShifterProcessor::resetAll() noexcept
{
    for (auto& c : chan)
        c.reset();
    os.reset();
    bad = false;
}

void FrequencyShifterProcessor::readParams (double bpm) noexcept
{
    sFreq.setTarget ((double) pFreq->load() + (double) pFine->load());
    sSpread.setTarget (std::clamp ((double) pSpread->load() * 0.01, 0.0, 1.0));
    sFeedback.setTarget (std::clamp ((double) pFeedback->load() * 0.01, 0.0, kFeedbackMax));

    double delayMs = (double) pDelay->load();
    if (pSync->load() > 0.5f)
        delayMs = dsp::beatsToSamples (bpm, divisionBeats ((int) std::lround ((double) pDivision->load())), 1000.0);
    delayMs = std::clamp (delayMs, 0.0, (double) kSyncDelayMaxMs);
    sDelay.setTarget (std::max (1.0, delayMs * 0.001 * fs2)); // at least one sample of the 2x domain in the loop

    lfo.setFrequency (std::clamp ((double) pLfoRate->load(), 0.01, 20.0));
    sDepth.setTarget (std::clamp ((double) pLfoDepth->load(), 0.0, 1000.0));
    sMode.setTarget (pMode->load() > 0.5f ? 1.0 : 0.0);

    const int wf = std::clamp ((int) std::lround ((double) pWaveform->load()), 0, (int) kNumWaveforms - 1);
    if (wf != wfCur)
    {
        wfPrev = wfCur;
        wfCur = wf;
        sWave.setCurrent (0.0);
        sWave.setTarget (1.0);
    }

    sMix.setTarget (std::clamp ((double) pMix->load() * 0.01, 0.0, 1.0));
    sGain.setTarget (dsp::dbToGain ((double) pOutGain->load()));
}

// ------------------------------------------------------------------------------------------ process
void FrequencyShifterProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2 || maxBlock <= 0)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    const auto tempo = dsp::readHostTempo (getPlayHead());
    readParams (tempo.bpm);

    const bool mono = isMonoOn();
    if (mono != monoState)
    {
        if (! mono) // the right channel has been idle: start it clean
            chan[1].reset();
        monoState = mono;
    }
    nProc = mono ? 1 : 2;

    peakIn[0] = peakIn[1] = peakOut[0] = peakOut[1] = 0.0;
    for (int pos = 0; pos < n; pos += maxBlock)
        processChunk (left + pos, right + pos, juce::jmin (maxBlock, n - pos));

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
}

void FrequencyShifterProcessor::processChunk (float* left, float* right, int len) noexcept
{
    const bool mono = nProc == 1;
    double* x0p = xin[0].data();
    double* x1p = xin[1].data();
    double* r0p = ring[0].data();
    double* r1p = ring[1].data();

    // ---------------------------------------------------------------- control per sample, input sanitising, dry ring
    for (int i = 0; i < len; ++i)
    {
        double v0 = std::isfinite (left[i]) ? (double) left[i] : 0.0;
        double v1 = std::isfinite (right[i]) ? (double) right[i] : 0.0;
        if (mono)
            v0 = v1 = 0.5 * (v0 + v1);
        peakIn[0] = std::max (peakIn[0], std::abs (v0));
        peakIn[1] = std::max (peakIn[1], std::abs (v1));
        x0p[i] = v0;
        x1p[i] = v1;
        const int ri = (ringPos + i) & ringMask;
        r0p[ri] = v0;
        r1p[ri] = v1;

        const double base = sFreq.next() + lfo.next() * sDepth.next();
        const double sp = sSpread.next();
        fCtl[0][(size_t) i] = base;
        fCtl[1][(size_t) i] = base * (1.0 - 2.0 * sp);
        fbCtl[(size_t) i] = sFeedback.next();
        dlyCtl[(size_t) i] = sDelay.next();
        modeCtl[(size_t) i] = sMode.next();
        wfCtl[(size_t) i] = sWave.next();
    }

    // ---------------------------------------------------------------- wet signal through the 2x domain
    for (int k = 0; k < nProc; ++k)
    {
        float* e = eBuf.getWritePointer (k);
        const double* x = xin[k].data();
        for (int i = 0; i < len; ++i)
            e[i] = (float) x[i];
    }
    juce::dsp::AudioBlock<float> block (eBuf.getArrayOfWritePointers(), (size_t) nProc, (size_t) len);
    auto up = os.upsample (block);
    for (int k = 0; k < nProc; ++k)
        runChannel (k, up.getChannelPointer ((size_t) k), len);
    os.downsample (up, block);
    for (int k = 0; k < nProc; ++k)
    {
        const float* e = eBuf.getReadPointer (k);
        double* w = wet[k].data();
        for (int i = 0; i < len; ++i)
        {
            w[i] = (double) e[i];
            if (! std::isfinite (w[i]))
            {
                w[i] = 0.0;
                bad = true;
            }
        }
    }

    // ---------------------------------------------------------------- mix with the delayed dry signal, output gain
    const double* w0 = wet[0].data();
    const double* w1 = wet[nProc - 1].data();
    for (int i = 0; i < len; ++i)
    {
        const double m = sMix.next();
        const double g = sGain.next();
        const int di = (ringPos + i - latency + ringSize) & ringMask;
        double o0 = (r0p[di] * (1.0 - m) + w0[i] * m) * g;
        double o1 = mono ? o0 : (r1p[di] * (1.0 - m) + w1[i] * m) * g;
        if (! std::isfinite (o0))
        {
            o0 = 0.0;
            bad = true;
        }
        if (! std::isfinite (o1))
        {
            o1 = 0.0;
            bad = true;
        }
        o0 = std::clamp (o0, -kLimit, kLimit);
        o1 = mono ? o0 : std::clamp (o1, -kLimit, kLimit);
        left[i] = (float) o0;
        right[i] = (float) o1;
        peakOut[0] = std::max (peakOut[0], std::abs (o0));
        peakOut[1] = std::max (peakOut[1], std::abs (o1));
    }

    ringPos = (ringPos + len) & ringMask;
    if (bad) // never let a non-finite value live in the filters
        resetAll();
}

void FrequencyShifterProcessor::runChannel (int k, float* data, int len) noexcept
{
    Channel& ch = chan[k];
    const double* fc = fCtl[k].data();
    const double* fb = fbCtl.data();
    const double* dl = dlyCtl.data();
    const double* mc = modeCtl.data();
    const double* wc = wfCtl.data();
    const double dcCoef = std::exp (-kTwoPi * kDcBlockHz / fs2);
    const double invFs2 = 1.0 / fs2;

    for (int j = 0; j < 2 * len; ++j)
    {
        const int i = j >> 1;
        const double f = fc[i];
        const double u = (double) data[j] + ch.fbIn;

        double si = 0.0, sq = 0.0;
        ch.hilbert.process (u, si, sq);
        ch.phase += kTwoPi * f * invFs2;
        if (ch.phase >= kTwoPi)
            ch.phase -= kTwoPi;
        else if (ch.phase < 0.0)
            ch.phase += kTwoPi;
        const double shifted = si * std::cos (ch.phase) - sq * std::sin (ch.phase);

        const double dt = std::max (std::abs (f) * invFs2, 1.0e-9);
        ch.carrier += std::abs (f) * invFs2;
        ch.carrier -= std::floor (ch.carrier);

        const double mm = mc[i];
        double s = shifted;
        if (mm > 0.0)
        {
            double c = carrierValue (wfCur, ch.carrier, dt);
            if (wc[i] < 1.0)
                c = wfPrev == wfCur ? c : c * wc[i] + carrierValue (wfPrev, ch.carrier, dt) * (1.0 - wc[i]);
            s = mm >= 1.0 ? u * c : shifted + (u * c - shifted) * mm;
        }
        if (! std::isfinite (s))
        {
            s = 0.0;
            bad = true;
        }
        data[j] = (float) s;

        // feedback: delay (at least one sample), DC blocker, soft saturation, gain
        ch.delay.write (s);
        const double d = ch.delay.read (dl[i] - 1.0);
        ch.delay.advance();
        const double dc = d - ch.dcX + dcCoef * ch.dcY;
        ch.dcX = d;
        ch.dcY = dc;
        ch.fbIn = fb[i] * softSaturate (dc);
    }
}
} // namespace ofx::fshift
