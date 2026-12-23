#include "SpectrumAnalyzerProcessor.h"

#include "SpectrumAnalyzerEditor.h"
#include "SpectrumAnalyzerIds.h"
#include "SpectrumAnalyzerPresets.h"
#include "SpectrumAnalyzerStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::spectrumanalyzer
{
using namespace core;

juce::AudioProcessor::BusesProperties SpectrumAnalyzerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout SpectrumAnalyzerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::view, "View", { "Spectrum", "Stereo field", "Meters" }, kViewSpectrum));
    l.add (makeChoice (ids::bands, "Bands", { "FFT line", "1/1 oct", "1/3 oct", "1/6 oct" }, kBandsOct3));
    l.add (makeChoice (ids::detector, "Detector", { "Peak", "RMS" }, kDetRms));
    l.add (makeChoice (ids::weighting, "Weighting", { "Flat", "A", "C", "Pink tilt" }, kWeightFlat));
    l.add (makeChoice (ids::source, "Source", { "Stereo", "Left", "Right", "Mid", "Side" }, kSrcStereo));
    l.add (makeChoice (ids::response, "Response", { "Slow", "Medium", "Fast" }, kRespMedium));
    l.add (makeChoice (ids::resolution, "Resolution", { "Low", "Medium", "High", "Max" }, 1));
    l.add (makeBool (ids::hold, "Max hold", false));
    l.add (makeBool (ids::freeze, "Freeze", false));
    return l;
}

SpectrumAnalyzerProcessor::SpectrumAnalyzerProcessor()
    : OfxProcessor (makeBuses(), "SpectrumAnalyzer", createLayout()),
      presets (apvts, "SpectrumAnalyzer", makeFactoryPresets())
{
    registerStrings();
    resolutionParam = apvts.getRawParameterValue (ids::resolution);
    responseParam = apvts.getRawParameterValue (ids::response);
    detectorParam = apvts.getRawParameterValue (ids::detector);
    holdParam = apvts.getRawParameterValue (ids::hold);
    fifoL.assign (kFifo, 0.0f);
    fifoR.assign (kFifo, 0.0f);
}

juce::AudioProcessorEditor* SpectrumAnalyzerProcessor::createEditor() { return new SpectrumAnalyzerEditor (*this); }

void SpectrumAnalyzerProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    msCoeff = dsp::timeToCoefficient (300.0, fs);
    msL = msR = 0.0;
    for (auto& t : truePeak)
        t.reset();
    correlation.prepare (fs, 300.0);
    fifoRead.store (fifoWrite.load());
}

void SpectrumAnalyzerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    for (int i = 0; i < n; ++i) // only non-finite samples are touched
    {
        if (! std::isfinite (l[i])) l[i] = 0.0f;
        if (! std::isfinite (r[i])) r[i] = 0.0f;
    }

    float pl = 0.0f, pr = 0.0f;
    double tl = 0.0, tr = 0.0;
    for (int i = 0; i < n; ++i)
    {
        pl = std::max (pl, std::abs (l[i]));
        pr = std::max (pr, std::abs (r[i]));
        tl = std::max (tl, truePeak[0].process (l[i]));
        tr = std::max (tr, truePeak[1].process (r[i]));
        msL = msCoeff * msL + (1.0 - msCoeff) * (double) l[i] * l[i];
        msR = msCoeff * msR + (1.0 - msCoeff) * (double) r[i] * r[i];
    }
    msL = dsp::flushTiny (msL);
    msR = dsp::flushTiny (msR);
    correlation.process (l, r, n);
    atomicMax (aPeakL, pl);
    atomicMax (aPeakR, pr);
    atomicMax (aTpL, (float) tl);
    atomicMax (aTpR, (float) tr);
    const double rl = std::sqrt (msL), rr = std::sqrt (msR);
    aRmsL.store ((float) dsp::gainToDb (rl), std::memory_order_relaxed);
    aRmsR.store ((float) dsp::gainToDb (rr), std::memory_order_relaxed);
    aCorr.store ((float) correlation.get(), std::memory_order_relaxed);
    aBal.store (rl + rr < 1.0e-9 ? 0.0f : (float) ((rr - rl) / (rr + rl)), std::memory_order_relaxed);

    // queue the input for the GUI (dropped when full)
    const size_t w = fifoWrite.load (std::memory_order_relaxed), rd = fifoRead.load (std::memory_order_acquire);
    const size_t count = std::min ((size_t) n, kFifo - (w - rd));
    for (size_t i = 0; i < count; ++i)
    {
        fifoL[(w + i) & (kFifo - 1)] = l[i];
        fifoR[(w + i) & (kFifo - 1)] = r[i];
    }
    fifoWrite.store (w + count, std::memory_order_release);

    if (isMonoOn())
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);
}

MeterValues SpectrumAnalyzerProcessor::takeMeters() noexcept
{
    MeterValues m;
    m.peakL = (float) dsp::gainToDb (aPeakL.exchange (0.0f));
    m.peakR = (float) dsp::gainToDb (aPeakR.exchange (0.0f));
    m.truePeakL = (float) dsp::gainToDb (aTpL.exchange (0.0f));
    m.truePeakR = (float) dsp::gainToDb (aTpR.exchange (0.0f));
    m.rmsL = aRmsL.load();
    m.rmsR = aRmsR.load();
    m.correlation = aCorr.load();
    m.balance = aBal.load();
    return m;
}

int SpectrumAnalyzerProcessor::drainFifo (float* l, float* r, int maxSamples) noexcept
{
    const size_t w = fifoWrite.load (std::memory_order_acquire), rd = fifoRead.load (std::memory_order_relaxed);
    const size_t count = std::min ((size_t) maxSamples, w - rd);
    for (size_t i = 0; i < count; ++i)
    {
        l[i] = fifoL[(rd + i) & (kFifo - 1)];
        r[i] = fifoR[(rd + i) & (kFifo - 1)];
    }
    fifoRead.store (rd + count, std::memory_order_release);
    return (int) count;
}

void SpectrumAnalyzerProcessor::discardPending() noexcept
{
    fifoRead.store (fifoWrite.load (std::memory_order_acquire), std::memory_order_release);
}

void SpectrumAnalyzerProcessor::configureAnalysers()
{
    const int order = 11 + std::clamp ((int) resolutionParam->load(), 0, 3);
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    if (order != preparedOrder || rate != preparedRate)
    {
        for (auto& a : analysers)
            a.prepare (rate, order);
        preparedOrder = order;
        preparedRate = rate;
    }
    static constexpr double kAveraging[3] = { 0.93, 0.8, 0.5 };
    const double avg = (int) detectorParam->load() == kDetPeak ? 0.0 : kAveraging[std::clamp ((int) responseParam->load(), 0, 2)];
    const double decay = holdParam->load() > 0.5f ? 0.0 : 20.0;
    for (auto& a : analysers)
    {
        a.setAveraging (avg);
        a.setPeakDecay (decay);
    }
}

void SpectrumAnalyzerProcessor::feedAnalysers (const float* l, const float* r, int n)
{
    configureAnalysers();
    if ((int) midScratch.size() < n)
    {
        midScratch.resize ((size_t) n);
        sideScratch.resize ((size_t) n);
    }
    for (int i = 0; i < n; ++i)
    {
        midScratch[(size_t) i] = 0.5f * (l[i] + r[i]);
        sideScratch[(size_t) i] = 0.5f * (l[i] - r[i]);
    }
    analysers[0].push (l, n);
    analysers[1].push (r, n);
    analysers[2].push (midScratch.data(), n);
    analysers[3].push (sideScratch.data(), n);
}

void SpectrumAnalyzerProcessor::updateAnalysers()
{
    for (auto& a : analysers)
        a.update();
}

void SpectrumAnalyzerProcessor::pump()
{
    float l[512], r[512];
    for (;;)
    {
        const int n = drainFifo (l, r, 512);
        if (n == 0)
            break;
        feedAnalysers (l, r, n);
        updateAnalysers();
    }
}

void SpectrumAnalyzerProcessor::resetAnalysers()
{
    for (auto& a : analysers)
        a.reset();
}
} // namespace ofx::spectrumanalyzer
