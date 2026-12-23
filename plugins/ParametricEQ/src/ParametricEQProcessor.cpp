#include "ParametricEQProcessor.h"

#include "ParametricEQEditor.h"
#include "ParametricEQPresets.h"
#include "ParametricEQStrings.h"

#include <ofx/dsp/Math.h>

#include <cmath>

namespace ofx::parametriceq
{
using namespace core;

namespace
{
    constexpr double kPi = 3.14159265358979323846;

    juce::String formatQ (float v)
    {
        return juce::String (v, v < 0.1f ? 3 : 2);
    }

    juce::String formatDb1 (float v)
    {
        return juce::String (v, 1);
    }

    double logCosh (double a) noexcept
    {
        const double x = std::abs (a);
        return x + std::log1p (std::exp (-2.0 * x)) - 0.69314718055994531;
    }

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
} // namespace

juce::AudioProcessor::BusesProperties ParametricEQProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ParametricEQProcessor::createLayout()
{
    APVTS::ParameterLayout layout;

    layout.add (makeChoice (ids::phaseMode, "Phase Mode", { "Zero latency", "Natural", "Linear" }, kZeroLatency));
    layout.add (makeChoice (ids::linearQuality, "Linear Quality", { "Low", "Medium", "High", "Max" }, 1));
    layout.add (makeFloat (ids::inGain, "Input Gain", linearRange (-36.0f, 36.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (ids::outGain, "Output Gain", linearRange (-36.0f, 36.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeBool (ids::autoGain, "Auto Gain", false));
    layout.add (makeFloat (ids::gainScale, "Gain Amount", linearRange (-200.0f, 200.0f, 1.0f), 100.0f, "%", 0));
    layout.add (makeChoice (ids::analyzer, "Analyzer", { "Off", "Pre", "Post", "Pre+Post" }, 2));
    layout.add (makeChoice (ids::analyzerSpeed, "Spectrum Speed", { "Slow", "Medium", "Fast" }, 1));
    layout.add (makeChoice (ids::analyzerRange, "Spectrum Range", { "60 dB", "90 dB", "120 dB" }, 1));
    layout.add (makeChoice (ids::abState, "A/B", { "A", "B" }, 0));
    layout.add (makeChoice (ids::character, "Character", { "Clean", "Subtle", "Warm" }, kClean));
    layout.add (makeFloat (ids::outPan, "Output Pan", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    layout.add (makeBool (ids::phaseInvL, "Invert Left", false));
    layout.add (makeBool (ids::phaseInvR, "Invert Right", false));

    static const char* const typeNames[] = { "Bell", "Low shelf", "High shelf", "Low cut", "High cut",
                                             "Notch", "Band-pass", "Tilt shelf", "All pass" };
    static const char* const slopeNames[] = { "6 dB/oct",  "12 dB/oct", "18 dB/oct", "24 dB/oct", "30 dB/oct",
                                              "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" };
    juce::StringArray types, slopes, places { "Stereo", "Left", "Right", "Mid", "Side" };
    for (auto* t : typeNames)
        types.add (t);
    for (auto* t : slopeNames)
        slopes.add (t);

    for (int b = 0; b < kNumBands; ++b)
    {
        const juce::String prefix = "Band " + juce::String (b + 1) + " ";
        // default frequencies: 24 values spread over the audio range
        const float defaultFreq = (float) std::round (25.0 * std::pow (18000.0 / 25.0, (double) b / (kNumBands - 1)));
        auto name = [&] (const char* s) { return (prefix + s).toStdString(); };

        layout.add (makeBool (ids::band (b, bpOn), name ("On").c_str(), false));
        layout.add (makeChoice (ids::band (b, bpType), name ("Type").c_str(), types, kBell));
        layout.add (makeFloat (ids::band (b, bpFreq), name ("Freq").c_str(), logRange (10.0f, 30000.0f), defaultFreq,
                               {}, 0, [] (float v, int) { return formatFrequency (v); }, parseFrequency));
        layout.add (makeFloat (ids::band (b, bpGain), name ("Gain").c_str(), linearRange (-30.0f, 30.0f, 0.1f), 0.0f,
                               "dB", 1));
        layout.add (makeFloat (ids::band (b, bpQ), name ("Q").c_str(), logRange (0.025f, 40.0f), 1.0f, {}, 2,
                               [] (float v, int) { return formatQ (v); }));
        layout.add (makeChoice (ids::band (b, bpSlope), name ("Slope").c_str(), slopes, 1));
        layout.add (makeChoice (ids::band (b, bpPlace), name ("Placement").c_str(), places, kStereo));
        layout.add (makeBool (ids::band (b, bpDyn), name ("Dynamic").c_str(), false));
        layout.add (makeFloat (ids::band (b, bpDynThr), name ("Dyn Threshold").c_str(), linearRange (-80.0f, 0.0f, 0.1f),
                               -30.0f, "dB", 1));
        layout.add (makeFloat (ids::band (b, bpDynRange), name ("Dyn Range").c_str(), linearRange (-30.0f, 30.0f, 0.1f),
                               -6.0f, "dB", 1, [] (float v, int) { return formatDb1 (v); }));
        layout.add (makeFloat (ids::band (b, bpDynAttack), name ("Dyn Attack").c_str(), logRange (0.1f, 200.0f), 10.0f,
                               {}, 1, [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
        layout.add (makeFloat (ids::band (b, bpDynRelease), name ("Dyn Release").c_str(), logRange (5.0f, 2000.0f),
                               100.0f, {}, 0, [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    }
    return layout;
}

ParametricEQProcessor::ParametricEQProcessor()
    : OfxProcessor (makeBuses(), "ParametricEQ", createLayout()),
      linear (access),
      presets (apvts, "ParametricEQ", makeFactoryPresets())
{
    registerStrings();
    access.bind (apvts);
    presets.setExcludedIds ({ "mono", "bypass", ids::abState });

    phaseChoice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (ids::phaseMode));
    qualityChoice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (ids::linearQuality));
    phaseIndex = phaseChoice->getParameterIndex();
    qualityIndex = qualityChoice->getParameterIndex();

    preAnalyser.prepare (44100.0, 12);
    postAnalyser.prepare (44100.0, 12);

    for (auto* p : getParameters())
        p->addListener (this);
    apvts.addParameterListener (ids::abState, this);
    updateLinearWanted();
}

ParametricEQProcessor::~ParametricEQProcessor()
{
    cancelPendingUpdate();
    apvts.removeParameterListener (ids::abState, this);
    for (auto* p : getParameters())
        p->removeListener (this);
    linear.stop();
}

juce::AudioProcessorEditor* ParametricEQProcessor::createEditor()
{
    return new ParametricEQEditor (*this);
}

int ParametricEQProcessor::latencyFor (int phaseMode, int quality, double sampleRate) noexcept
{
    return phaseMode == kLinear ? LinearEngine::latencyFor (quality, sampleRate) : 0;
}

// ------------------------------------------------------------------------------------ listeners
void ParametricEQProcessor::parameterValueChanged (int index, float)
{
    generation.fetch_add (1);
    linear.parametersChanged();
    if (index == phaseIndex || index == qualityIndex)
    {
        updateLinearWanted();
        updateLatency (false);
    }
}

void ParametricEQProcessor::parameterChanged (const juce::String& parameterId, float)
{
    if (parameterId == ids::abState)
        abChanged();
}

void ParametricEQProcessor::updateLinearWanted()
{
    linear.setWanted (phaseChoice->getIndex() == kLinear, qualityChoice->getIndex());
}

void ParametricEQProcessor::updateLatency (bool force)
{
    const int latency = latencyFor (phaseChoice->getIndex(), qualityChoice->getIndex(), sampleRateValue.load());
    if (! force && latency == getLatencySamples())
        return;
    if (force || juce::MessageManager::existsAndIsCurrentThread())
        setLatencySamples (latency);
    else
    {
        pendingLatency.store (latency);
        triggerAsyncUpdate();
    }
}

void ParametricEQProcessor::handleAsyncUpdate()
{
    setLatencySamples (pendingLatency.load());
}

void ParametricEQProcessor::releaseResources()
{
    linear.stop();
}

void ParametricEQProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    {
        const juce::ScopedValueSetter<bool> guard (restoring, true);
        OfxProcessor::setStateInformation (data, sizeInBytes);
    }
    generation.fetch_add (1);
    linear.parametersChanged();
    updateLinearWanted();
    updateLatency (false);
}

// ------------------------------------------------------------------------------------------ A/B
juce::String ParametricEQProcessor::captureBands() const
{
    juce::String s;
    for (int b = 0; b < kNumBands; ++b)
        for (int p = 0; p < kNumBandParams; ++p)
            s << juce::String (apvts.getParameter (ids::band (b, p))->getValue(), 6) << ' ';
    return s;
}

void ParametricEQProcessor::applyBands (const juce::String& values)
{
    juce::StringArray tokens;
    tokens.addTokens (values, " ", "");
    tokens.removeEmptyStrings();
    int i = 0;
    for (int b = 0; b < kNumBands; ++b)
        for (int p = 0; p < kNumBandParams; ++p, ++i)
            if (i < tokens.size())
                apvts.getParameter (ids::band (b, p))->setValueNotifyingHost (tokens[i].getFloatValue());
}

void ParametricEQProcessor::abChanged()
{
    if (restoring || swappingAb)
        return;
    const juce::ScopedValueSetter<bool> guard (swappingAb, true);
    auto tree = apvts.state.getOrCreateChildWithName ("AB", nullptr);
    const auto live = captureBands();
    auto stored = tree.getProperty ("other").toString();
    if (stored.isEmpty())
        stored = live; // B starts as a copy of A
    tree.setProperty ("other", live, nullptr);
    applyBands (stored);
}

void ParametricEQProcessor::copyActiveToOther()
{
    auto tree = apvts.state.getOrCreateChildWithName ("AB", nullptr);
    tree.setProperty ("other", captureBands(), nullptr);
}

// -------------------------------------------------------------------------------------- analysers
void ParametricEQProcessor::updateAnalysers()
{
    const juce::SpinLock::ScopedTryLockType lock (analyserLock);
    if (! lock.isLocked())
        return;
    const int speed = (int) apvts.getRawParameterValue (ids::analyzerSpeed)->load();
    const double averaging = speed == 0 ? 0.9 : speed == 1 ? 0.75 : 0.5;
    const double decay = speed == 0 ? 8.0 : speed == 1 ? 16.0 : 36.0;
    for (auto* a : { &preAnalyser, &postAnalyser })
    {
        a->setAveraging (averaging);
        a->setPeakDecay (decay);
        a->update();
    }
}

bool ParametricEQProcessor::getAnalyserSpectrum (bool post, std::vector<float>& dbOut, double& sampleRateOut)
{
    const juce::SpinLock::ScopedTryLockType lock (analyserLock);
    if (! lock.isLocked())
        return false;
    const auto& a = post ? postAnalyser : preAnalyser;
    dbOut = a.getSpectrumDb();
    sampleRateOut = a.getSampleRate();
    return ! dbOut.empty();
}

// --------------------------------------------------------------------------------------------- dsp
double ParametricEQProcessor::Saturator::process (double x, double k, double bias, double dcCoeff) noexcept
{
    // first-order antiderivative anti-aliasing of g(u) = tanh(k u) / k, with an optional bias that
    // adds even harmonics; the small-signal gain is normalised to 1 and the bias offset removed.
    const double u = x + bias, u1 = x1 + bias;
    x1 = x;
    const double du = u - u1;
    double y;
    if (std::abs (du) < 1.0e-6)
        y = std::tanh (k * 0.5 * (u + u1)) / k;
    else
        y = (logCosh (k * u) - logCosh (k * u1)) / (k * k * du);
    const double c = std::cosh (k * bias);
    y = (y - std::tanh (k * bias) / k) * c * c;
    if (bias != 0.0)
    {
        const double out = y - dcX + dcCoeff * dcY;
        dcX = y;
        dcY = out;
        return out;
    }
    return y;
}

void ParametricEQProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    sampleRateValue.store (sampleRate);
    access.read (snap);

    iir.prepare (fs);
    linear.prepare (fs, snap.g.phaseMode == kLinear, snap.g.quality);
    reserveBypassLatency (LinearEngine::latencyFor (3, fs));
    {
        const juce::SpinLock::ScopedLockType lock (analyserLock);
        preAnalyser.prepare (fs, 12);
        postAnalyser.prepare (fs, 12);
    }

    curMode = -1;
    switching = false;
    swGain = swStart = swEnd = 1.0;
    inGainCur = dsp::dbToGain (snap.g.inGain);
    outGainCur = dsp::dbToGain (snap.g.outGain);
    const double theta = (snap.g.outPan * 0.01 + 1.0) * kPi * 0.25;
    panLCur = std::sqrt (2.0) * std::cos (theta);
    panRCur = std::sqrt (2.0) * std::sin (theta);
    autoDb = 0.0;
    lastAutoGeneration = 0;
    lastAutoMode = -2;
    for (auto& s : sat)
        s.reset();
    updateLatency (true);
}

void ParametricEQProcessor::performSwitch() noexcept
{
    if (curMode == kLinear)
        linear.release();
    iir.reset();
    const int wantMode = snap.g.phaseMode;
    if (wantMode == kLinear)
        curMode = linear.adopt (snap.g.quality) ? (int) kLinear : (int) kZeroLatency;
    else
        curMode = wantMode;
    switching = false;
}

void ParametricEQProcessor::updateMode (int chunk) noexcept
{
    const int wantMode = snap.g.phaseMode, wantQ = snap.g.quality;
    if (curMode < 0)
    {
        if (wantMode == kLinear && linear.adopt (wantQ))
            curMode = kLinear;
        else
            curMode = wantMode == kLinear ? (int) kZeroLatency : wantMode;
        swGain = swStart = swEnd = 1.0;
        switching = false;
        return;
    }

    const bool linearWanted = wantMode == kLinear;
    const bool need = wantMode != curMode || (linearWanted && curMode == kLinear && linear.activeQuality() != wantQ);
    const bool can = ! (need && linearWanted) || linear.hasReady (wantQ);
    switching = need && can;

    const double step = (double) chunk / (0.004 * fs);
    swStart = swGain;
    swGain = switching ? std::max (0.0, swGain - step) : std::min (1.0, swGain + step);
    swEnd = swGain;
}

void ParametricEQProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    access.read (snap);
    const bool mono = isMonoOn();
    linear.tick();

    constexpr int kChunk = IirEngine::kChunk;
    const double inTarget = dsp::dbToGain (snap.g.inGain);
    const int character = snap.g.character;
    const double satK = character == kSubtle ? 0.3 : 0.5;
    const double satBias = character == kWarm ? 0.15 : 0.0;
    const double dcCoeff = std::exp (-2.0 * kPi * 5.0 / fs);
    const double theta = (snap.g.outPan * 0.01 + 1.0) * kPi * 0.25;
    const double panLT = std::sqrt (2.0) * std::cos (theta), panRT = std::sqrt (2.0) * std::sin (theta);
    const bool analysePre = snap.g.analyzer == 1 || snap.g.analyzer == 3;
    const bool analysePost = snap.g.analyzer == 2 || snap.g.analyzer == 3;

    float inPeak[2] = { 0.0f, 0.0f }, outPeak[2] = { 0.0f, 0.0f };

    for (int pos = 0; pos < n; pos += kChunk)
    {
        const int m = std::min (kChunk, n - pos);
        updateMode (m);

        // ---- auto gain (recomputed only when something changed)
        const bool autoOn = snap.g.autoGain;
        const uint32_t gen = generation.load();
        if (autoOn != lastAutoOn || curMode != lastAutoMode || (autoOn && (gen != lastAutoGeneration || mono != lastAutoMono)))
        {
            autoDb = autoOn ? computeAutoGainDb (snap, fs, curMode == kZeroLatency ? DesignMode::Bilinear : DesignMode::Matched)
                            : 0.0;
            lastAutoGeneration = gen;
            lastAutoMode = curMode;
            lastAutoMono = mono;
            lastAutoOn = autoOn;
            meters.set (kMeterAutoGain, (float) autoDb);
        }

        const double inStart = inGainCur;
        inGainCur += (inTarget - inGainCur) * 0.2;
        const double inEnd = inGainCur;
        const double outTarget = dsp::dbToGain ((double) snap.g.outGain + autoDb);
        const double outStart = outGainCur, panLStart = panLCur, panRStart = panRCur;
        outGainCur += (outTarget - outGainCur) * 0.2;
        panLCur += (panLT - panLCur) * 0.2;
        panRCur += (panRT - panRCur) * 0.2;

        // ---- input
        double a[kChunk], b[kChunk];
        float fl[kChunk], fr[kChunk];
        for (int i = 0; i < m; ++i)
        {
            float xl = L[pos + i], xr = R[pos + i];
            if (! std::isfinite (xl))
                xl = 0.0f;
            if (! std::isfinite (xr))
                xr = 0.0f;
            inPeak[0] = std::max (inPeak[0], std::abs (xl));
            inPeak[1] = std::max (inPeak[1], std::abs (xr));
            const double g = inStart + (inEnd - inStart) * (double) (i + 1) / m;
            if (mono)
                a[i] = b[i] = 0.5 * ((double) xl + (double) xr) * g;
            else
            {
                a[i] = (double) xl * g;
                b[i] = (double) xr * g;
            }
        }
        if (analysePre)
        {
            for (int i = 0; i < m; ++i)
            {
                fl[i] = (float) a[i];
                fr[i] = (float) b[i];
            }
            preAnalyser.pushStereo (fl, fr, m);
        }

        // ---- equaliser
        if (curMode == kLinear && linear.activeQuality() >= 0)
        {
            for (int i = 0; i < m; ++i)
            {
                fl[i] = (float) a[i];
                fr[i] = (float) b[i];
            }
            linear.process (fl, fr, m);
            for (int i = 0; i < m; ++i)
            {
                a[i] = (double) fl[i];
                b[i] = mono ? a[i] : (double) fr[i];
            }
        }
        else
        {
            iir.process (a, b, m, snap, mono, curMode == kNatural ? DesignMode::Matched : DesignMode::Bilinear);
            if (mono)
                for (int i = 0; i < m; ++i)
                    b[i] = a[i];
        }

        // ---- output stage
        bool finite = true;
        for (int i = 0; i < m; ++i)
        {
            const double t = (double) (i + 1) / m;
            const double sw = swStart + (swEnd - swStart) * t;
            const double go = (outStart + (outGainCur - outStart) * t) * sw;
            double x = a[i] * go, y = b[i] * go;
            if (character != kClean)
            {
                x = sat[0].process (x, satK, satBias, dcCoeff);
                y = mono ? x : sat[1].process (y, satK, satBias, dcCoeff);
            }
            if (! mono)
            {
                x *= panLStart + (panLCur - panLStart) * t;
                y *= panRStart + (panRCur - panRStart) * t;
                if (snap.g.invL)
                    x = -x;
                if (snap.g.invR)
                    y = -y;
            }
            if (mono)
                y = x;
            x = bound (x);
            y = bound (y);
            finite = finite && std::isfinite (x) && std::isfinite (y);
            fl[i] = (float) x;
            fr[i] = (float) y;
        }

        if (! finite)
        {
            iir.reset();
            linear.reset();
            for (auto& s : sat)
                s.reset();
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
        if (analysePost)
            postAnalyser.pushStereo (fl, fr, m);

        if (switching && swGain <= 0.0)
            performSwitch();
    }

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeak[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (inPeak[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (outPeak[1]));
}
} // namespace ofx::parametriceq
