#include "LoudnessMeterProcessor.h"

#include "LoudnessMeterEditor.h"
#include "LoudnessMeterIds.h"
#include "LoudnessMeterPresets.h"
#include "LoudnessMeterStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::loudnessmeter
{
using namespace core;

juce::AudioProcessor::BusesProperties LoudnessMeterProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout LoudnessMeterProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::preset, "Standard", { "EBU R128 -23", "ATSC -24", "Streaming -14", "Podcast -16", "Custom" }, kEbuR128));
    l.add (makeFloat (ids::target, "Target", linearRange (-40.0f, -5.0f, 0.1f), -23.0f, "LUFS", 1));
    l.add (makeFloat (ids::truePeakMax, "True peak max", linearRange (-9.0f, 0.0f, 0.1f), -1.0f, "dBTP", 1));
    l.add (makeFloat (ids::shortMax, "Short-term max", linearRange (-40.0f, 0.0f, 0.1f), -20.0f, "LUFS", 1));
    l.add (makeFloat (ids::shortMin, "Short-term min", linearRange (-50.0f, -10.0f, 0.1f), -26.0f, "LUFS", 1));
    l.add (makeChoice (ids::momentaryScale, "History Range", { "EBU +9", "EBU +18" }, 0));
    l.add (makeChoice (ids::channels, "Channels", { "Stereo", "Mono" }, 0));
    l.add (makeBool (ids::followTransport, "Sync to Playback", false));
    l.add (makeChoice (ids::integration, "Integration", { "Play", "Pause", "Reset" }, kPlay));
    l.add (makeFloat (ids::inputGain, "Input gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::truePeakLimiter, "True-peak limiter", false));
    l.add (makeBool (ids::hpOn, "High-pass filter", false));
    l.add (makeFloat (ids::hpFreq, "High-pass frequency", logRange (20.0f, 500.0f), 80.0f, "Hz", 0,
                      [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeBool (ids::lpOn, "Low-pass filter", false));
    l.add (makeFloat (ids::lpFreq, "Low-pass frequency", logRange (2000.0f, 20000.0f), 8000.0f, "Hz", 0,
                      [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeChoice (ids::meterMode, "Bar meters", { "L/R", "Sum/Diff" }, kMeterLR));
    return l;
}

LoudnessMeterProcessor::LoudnessMeterProcessor()
    : OfxProcessor (makeBuses(), "LoudnessMeter", createLayout()),
      presets (apvts, "LoudnessMeter", makeFactoryPresets())
{
    registerStrings();
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    integrationParam = P (ids::integration);
    followParam = P (ids::followTransport);
    channelsParam = P (ids::channels);
    inputGainParam = P (ids::inputGain);
    limiterParam = P (ids::truePeakLimiter);
    ceilingParam = P (ids::truePeakMax);
    hpOnParam = P (ids::hpOn);
    hpFreqParam = P (ids::hpFreq);
    lpOnParam = P (ids::lpOn);
    lpFreqParam = P (ids::lpFreq);
    meterModeParam = P (ids::meterMode);
    histMomentary.assign ((size_t) kHistory, -120.0f);
    histShort.assign ((size_t) kHistory, -120.0f);
}

juce::AudioProcessorEditor* LoudnessMeterProcessor::createEditor() { return new LoudnessMeterEditor (*this); }

void LoudnessMeterProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    meter.prepare (fs);
    // Limiter timing. need[t] is the gain the peak seen at time t requires (the detector sees the audio 6 samples
    // late). A running minimum over 2W-1 values followed by a mean over W values is <= need[t'] for every t' in a
    // window of W samples; the lookahead is chosen so the audio sample sits in the middle of that window.
    window = std::max (8, (int) std::lround (0.001 * fs));
    lookahead = window + 5 + (window - 1) / 2;
    int n = 16;
    while (n < lookahead + 2)
        n <<= 1;
    delayMask = n - 1;
    for (auto& d : delayBuf)
        d.assign ((size_t) n, 0.0f);
    delayPos = 0;
    needRing.assign ((size_t) (2 * window), 1.0f);
    minRing.assign ((size_t) window, 1.0f);
    needPos = minPos = 0;
    for (auto& d : limiterDetector) d.reset();
    for (auto& d : outDetector) d.reset();
    gainState = 1.0;
    releaseCoeff = dsp::timeToCoefficient (80.0, fs);
    barAttack = dsp::timeToCoefficient (3.0, fs);
    barRelease = dsp::timeToCoefficient (650.0, fs);
    for (int c = 0; c < 2; ++c)
    {
        hp[c].reset();
        lp[c].reset();
    }
    hpCache = lpCache = -1.0f;
    setLatencySamples (lookahead);
    lastIntegration = (int) integrationParam->load();
    havePlayState = false;
    resetMeasurement();
}

void LoudnessMeterProcessor::onHostReset() noexcept
{
    // limiter delay / lookahead state and measurement filters; the loudness measurement itself (integrated value,
    // range, true-peak maximum, history) is a result the user reads after stopping: it is not touched
    for (auto& d : delayBuf)
        std::fill (d.begin(), d.end(), 0.0f);
    delayPos = 0;
    std::fill (needRing.begin(), needRing.end(), 1.0f);
    std::fill (minRing.begin(), minRing.end(), 1.0f);
    needPos = minPos = 0;
    for (auto& d : limiterDetector) d.reset();
    for (auto& d : outDetector) d.reset();
    gainState = 1.0;
    for (int c = 0; c < 2; ++c)
    {
        hp[c].reset();
        lp[c].reset();
    }
}

void LoudnessMeterProcessor::resetMeasurement() noexcept
{
    meter.reset();
    maxTruePeak = 0.0;
    overCount = 0;
    inOver = false;
    histCount.store (0);
    sinceHistory = 0;
    sincePublish = 1 << 30; // publish at the end of this block
}

void LoudnessMeterProcessor::publish() noexcept
{
    pMomentary.store ((float) meter.getMomentary());
    pShort.store ((float) meter.getShortTerm());
    pIntegrated.store ((float) meter.getIntegrated());
    pRange.store ((float) meter.getLoudnessRange());
    pTruePeak.store ((float) dsp::gainToDb (maxTruePeak));
    pOvers.store (overCount);
}

void LoudnessMeterProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;
    float* ch[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (ch[c][i]))
                ch[c][i] = 0.0f;

    // ---- transport and integration state
    bool playing = true;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            playing = pos->getIsPlaying();
    const bool follow = followParam->load() > 0.5f;
    const int integ = (int) integrationParam->load();
    bool doReset = resetRequested.exchange (false);
    if (integ == kResetState && lastIntegration != kResetState)
        doReset = true;
    lastIntegration = integ;
    if (follow && havePlayState && playing && ! lastPlaying)
        doReset = true; // playback started: a new measurement run
    lastPlaying = playing;
    havePlayState = true;
    if (doReset)
        resetMeasurement();
    const bool integrating = integ == kPlay && (! follow || playing);

    // ---- limiter, always running (constant latency); gain applied only when enabled
    const bool limit = limiterParam->load() > 0.5f;
    const double ceiling = dsp::dbToGain (ceilingParam->load());
    const int W = window;
    for (int i = 0; i < n; ++i)
    {
        const float inL = ch[0][i], inR = ch[1][i];
        const double tp = std::max (limiterDetector[0].process (inL), limiterDetector[1].process (inR));
        needRing[(size_t) needPos] = (float) (tp > ceiling ? ceiling / tp : 1.0);
        needPos = (needPos + 1) % (2 * W);
        float mn = 1.0f; // minimum of the last 2W-1 requirements
        for (int k = 1; k <= 2 * W - 1; ++k)
            mn = std::min (mn, needRing[(size_t) ((needPos - k + 2 * W) % (2 * W))]);
        minRing[(size_t) minPos] = mn;
        minPos = (minPos + 1) % W;
        double avg = 0.0;
        for (int k = 0; k < W; ++k)
            avg += minRing[(size_t) k];
        avg /= W;
        gainState = avg < gainState ? avg : gainState + (avg - gainState) * (1.0 - releaseCoeff);
        const double g = limit ? gainState : 1.0;

        delayBuf[0][(size_t) delayPos] = inL;
        delayBuf[1][(size_t) delayPos] = inR;
        const int rp = (delayPos - lookahead) & delayMask;
        delayPos = (delayPos + 1) & delayMask;
        ch[0][i] = (float) (delayBuf[0][(size_t) rp] * g);
        ch[1][i] = (float) (delayBuf[1][(size_t) rp] * g);
    }

    // ---- measurement of the output (before the mono switch)
    const double trim = dsp::dbToGain (inputGainParam->load());
    const bool monoMeasure = (int) channelsParam->load() == 1;
    const bool hpOn = hpOnParam->load() > 0.5f, lpOn = lpOnParam->load() > 0.5f;
    if (hpFreqParam->load() != hpCache)
    {
        hpCache = hpFreqParam->load();
        const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, hpCache, 0.70710678);
        hp[0].setCoeffs (c);
        hp[1].setCoeffs (c);
    }
    if (lpFreqParam->load() != lpCache)
    {
        lpCache = lpFreqParam->load();
        const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, lpCache, 0.70710678);
        lp[0].setCoeffs (c);
        lp[1].setCoeffs (c);
    }
    const bool sumDiff = (int) meterModeParam->load() == kMeterSumDiff;
    float ml[256], mr[256];
    for (int pos = 0; pos < n; pos += 256)
    {
        const int c = std::min (256, n - pos);
        for (int i = 0; i < c; ++i)
        {
            const double l = ch[0][pos + i], r = ch[1][pos + i];
            // true peak and bars see the unfiltered signal
            if (integrating)
                maxTruePeak = std::max ({ maxTruePeak, outDetector[0].process (l * trim), outDetector[1].process (r * trim) });
            else
            {
                outDetector[0].process (l * trim);
                outDetector[1].process (r * trim);
            }
            const double over = std::max (std::abs (l), std::abs (r));
            if (over >= 1.0 && ! inOver)
                ++overCount;
            inOver = over >= 1.0;
            const double b0 = sumDiff ? 0.5 * (l + r) : l, b1 = sumDiff ? 0.5 * (l - r) : r;
            const double a0 = std::abs (b0), a1 = std::abs (b1);
            barEnv[0] = a0 > barEnv[0] ? barAttack * barEnv[0] + (1.0 - barAttack) * a0 : barRelease * barEnv[0];
            barEnv[1] = a1 > barEnv[1] ? barAttack * barEnv[1] + (1.0 - barAttack) * a1 : barRelease * barEnv[1];

            double ml_ = l * trim, mr_ = r * trim;
            if (hpOn) { ml_ = hp[1].process (hp[0].process (ml_)); mr_ = hp[1].process (hp[0].process (mr_)); }
            if (lpOn) { ml_ = lp[1].process (lp[0].process (ml_)); mr_ = lp[1].process (lp[0].process (mr_)); }
            if (monoMeasure)
            {
                ml_ = 0.5 * (ml_ + mr_);
                mr_ = 0.0;
            }
            ml[i] = (float) ml_;
            mr[i] = (float) mr_;
        }
        if (integrating)
            meter.process (ml, mr, c);
    }
    barEnv[0] = dsp::flushTiny (barEnv[0]);
    barEnv[1] = dsp::flushTiny (barEnv[1]);
    pBarL.store ((float) dsp::gainToDb (barEnv[0]), std::memory_order_relaxed);
    pBarR.store ((float) dsp::gainToDb (barEnv[1]), std::memory_order_relaxed);

    // ---- publish at most every 50 ms; history once a second
    sincePublish += n;
    if (sincePublish >= (int) (0.05 * fs))
    {
        sincePublish = 0;
        publish();
    }
    if (integrating)
    {
        sinceHistory += n;
        if (sinceHistory >= (int) fs)
        {
            sinceHistory -= (int) fs;
            const int idx = histCount.load (std::memory_order_relaxed);
            histMomentary[(size_t) (idx % kHistory)] = (float) meter.getMomentary();
            histShort[(size_t) (idx % kHistory)] = (float) meter.getShortTerm();
            histCount.store (idx + 1, std::memory_order_release);
        }
    }

    if (isMonoOn())
        for (int i = 0; i < n; ++i)
            ch[0][i] = ch[1][i] = 0.5f * (ch[0][i] + ch[1][i]);
}

LoudnessMeterValues LoudnessMeterProcessor::getValues() const noexcept
{
    LoudnessMeterValues v;
    v.momentary = pMomentary.load();
    v.shortTerm = pShort.load();
    v.integrated = pIntegrated.load();
    v.range = pRange.load();
    v.truePeakDb = pTruePeak.load();
    v.barL = pBarL.load();
    v.barR = pBarR.load();
    v.overs = pOvers.load();
    return v;
}

int LoudnessMeterProcessor::copyHistory (std::vector<float>& m, std::vector<float>& s) const
{
    const int count = histCount.load (std::memory_order_acquire);
    const int num = std::min (count, kHistory);
    m.resize ((size_t) num);
    s.resize ((size_t) num);
    for (int i = 0; i < num; ++i)
    {
        const int idx = (count - num + i) % kHistory;
        m[(size_t) i] = histMomentary[(size_t) idx];
        s[(size_t) i] = histShort[(size_t) idx];
    }
    return num;
}
} // namespace ofx::loudnessmeter
