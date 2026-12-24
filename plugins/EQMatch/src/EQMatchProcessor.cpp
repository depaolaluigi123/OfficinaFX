#include "EQMatchProcessor.h"

#include "EQMatchEditor.h"
#include "EQMatchPresets.h"
#include "EQMatchStrings.h"

#include <cstring>

namespace ofx::eqmatch
{
using namespace core;

namespace
{
    const char* const kCurveProperty[kNumSlots] = { "sourceCurve", "referenceCurve" };
    const char* const kSecondsProperty[kNumSlots] = { "sourceSeconds", "referenceSeconds" };
    constexpr const char* kNameProperty = "referenceFile";
    constexpr double kPublishSeconds = 0.1;

    float clean (float x) noexcept { return std::isfinite (x) ? x : 0.0f; }
} // namespace

juce::AudioProcessor::BusesProperties EQMatchProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
}

juce::AudioProcessorValueTreeState::ParameterLayout EQMatchProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeBool (ids::learnSource, "Learn source", false));
    l.add (makeBool (ids::learnReference, "Learn reference", false));
    l.add (makeFloat (ids::amount, "Amount", linearRange (0.0f, 150.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::smoothing, "Smoothing", linearRange (0.0f, 100.0f, 1.0f), 40.0f, "%", 0));
    l.add (makeFloat (ids::lowFreq, "Low frequency", logRange (20.0f, 1000.0f), 40.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    l.add (makeFloat (ids::highFreq, "High frequency", logRange (1000.0f, 20000.0f), 16000.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    l.add (makeFloat (ids::maxGain, "Max gain", linearRange (3.0f, 24.0f, 0.1f), 12.0f, "dB", 1));
    l.add (makeChoice (ids::phase, "Phase", { "Linear", "Minimum" }, kLinear));
    l.add (makeBool (ids::levelMatch, "Level match", true));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

EQMatchProcessor::EQMatchProcessor()
    : OfxProcessor (makeBuses(), "EQMatch", createLayout()),
      presets (apvts, "EQMatch", makeFactoryPresets())
{
    registerStrings();
    presets.setExcludedIds ({ "mono", "bypass", ids::learnSource, ids::learnReference });
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    learnSrcPtr = raw (ids::learnSource);
    learnRefPtr = raw (ids::learnReference);
    amountPtr = raw (ids::amount);
    smoothPtr = raw (ids::smoothing);
    lowPtr = raw (ids::lowFreq);
    highPtr = raw (ids::highFreq);
    maxGainPtr = raw (ids::maxGain);
    phasePtr = raw (ids::phase);
    levelPtr = raw (ids::levelMatch);
    outGainPtr = raw (ids::outGain);
    for (auto& c : correction)
        c.store (0.0f);

    learnSrcIndex = apvts.getParameter (ids::learnSource)->getParameterIndex();
    learnRefIndex = apvts.getParameter (ids::learnReference)->getParameterIndex();
    phaseIndex = apvts.getParameter (ids::phase)->getParameterIndex();
    apvts.getParameter (ids::learnSource)->addListener (this);
    apvts.getParameter (ids::learnReference)->addListener (this);
    apvts.getParameter (ids::phase)->addListener (this);
}

EQMatchProcessor::~EQMatchProcessor()
{
    cancelPendingUpdate();
    apvts.getParameter (ids::learnSource)->removeListener (this);
    apvts.getParameter (ids::learnReference)->removeListener (this);
    apvts.getParameter (ids::phase)->removeListener (this);
    loader.cancel();
    worker.stopThread (10000);
}

juce::AudioProcessorEditor* EQMatchProcessor::createEditor()
{
    return new EQMatchEditor (*this);
}

// ------------------------------------------------------------------------------------ parameters
void EQMatchProcessor::parameterValueChanged (int index, float newValue)
{
    const bool onMessageThread = juce::MessageManager::existsAndIsCurrentThread();
    if (index == phaseIndex)
    {
        if (onMessageThread)
            applyLatency (newValue > 0.5f ? kMinimum : kLinear); // the raw parameter value is not updated yet
        else
        {
            needLatency.store (true);
            triggerAsyncUpdate();
        }
    }
    else if ((index == learnSrcIndex || index == learnRefIndex) && newValue > 0.5f)
    {
        // only one of the two can learn: the one switched on last wins
        const bool sourceOn = index == learnSrcIndex;
        if (onMessageThread)
            turnOff (sourceOn ? ids::learnReference : ids::learnSource);
        else
        {
            (sourceOn ? needReferenceOff : needSourceOff).store (true);
            triggerAsyncUpdate();
        }
    }
}

void EQMatchProcessor::handleAsyncUpdate()
{
    if (needLatency.exchange (false))
        applyLatency();
    if (needSourceOff.exchange (false))
        turnOff (ids::learnSource);
    if (needReferenceOff.exchange (false))
        turnOff (ids::learnReference);
}

void EQMatchProcessor::turnOff (const char* id)
{
    if (auto* p = apvts.getParameter (id))
        if (p->getValue() > 0.5f)
            p->setValueNotifyingHost (0.0f);
}

void EQMatchProcessor::applyLatency (int phase)
{
    const int latency = getLatencyFor (phase >= 0 ? phase : (int) std::lround (phasePtr->load()));
    if (latency > 0 && latency != getLatencySamples())
        setLatencySamples (latency);
}

// ------------------------------------------------------------------------------------ GUI side
void EQMatchProcessor::getCorrection (Curve& out) const noexcept
{
    for (size_t i = 0; i < (size_t) kBands; ++i)
        out[i] = correction[i].load (std::memory_order_relaxed);
}

bool EQMatchProcessor::isLearning (int slot) const noexcept
{
    const bool src = learnSrcPtr->load() > 0.5f;
    return slot == kSource ? src : (! src && learnRefPtr->load() > 0.5f);
}

void EQMatchProcessor::clearCurve (int slot)
{
    slots[(size_t) slot].invalidate();
}

void EQMatchProcessor::swapCurves()
{
    Curve a, b;
    const bool va = slots[kSource].read (a), vb = slots[kReference].read (b);
    const float sa = slots[kSource].getSeconds(), sb = slots[kReference].getSeconds();
    if (vb)
        slots[kSource].write (b, sb);
    else
        slots[kSource].invalidate();
    if (va)
        slots[kReference].write (a, sa);
    else
        slots[kReference].invalidate();
}

void EQMatchProcessor::setReference (const Curve& curve, float seconds, const juce::String& name)
{
    slots[kReference].write (curve, seconds);
    const juce::ScopedLock lock (nameLock);
    referenceName = name;
    referenceNameVersion = slots[kReference].getVersion();
}

juce::String EQMatchProcessor::getReferenceName() const
{
    const juce::ScopedLock lock (nameLock);
    return slots[kReference].isValid() && referenceNameVersion == slots[kReference].getVersion() ? referenceName : juce::String();
}

void EQMatchProcessor::loadReferenceFile (const juce::File& file)
{
    loader.start (file);
}

EQMatchProcessor::LoadInfo EQMatchProcessor::getLoadInfo() const noexcept
{
    return { loader.getState(), loader.getError(), loader.getProgress() };
}

// ------------------------------------------------------------------------------------ state
void EQMatchProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    for (int s = 0; s < kNumSlots; ++s)
    {
        state.removeProperty (kCurveProperty[s], nullptr);
        state.removeProperty (kSecondsProperty[s], nullptr);
        Curve c;
        if (slots[(size_t) s].read (c))
        {
            state.setProperty (kCurveProperty[s], encodeCurve (c), nullptr);
            state.setProperty (kSecondsProperty[s], (double) slots[(size_t) s].getSeconds(), nullptr);
        }
    }
    state.removeProperty (kNameProperty, nullptr);
    if (const auto name = getReferenceName(); name.isNotEmpty())
        state.setProperty (kNameProperty, name, nullptr);
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("ofxVersion", kStateVersion);
        copyXmlToBinary (*xml, dest);
    }
}

void EQMatchProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    loader.cancel();
    OfxProcessor::setStateInformation (data, size);
    turnOff (ids::learnSource); // a session never opens in the middle of a measurement
    turnOff (ids::learnReference);
    for (int s = 0; s < kNumSlots; ++s)
    {
        Curve c;
        if (decodeCurve (xml->getStringAttribute (kCurveProperty[s]), c))
            slots[(size_t) s].write (c, (float) xml->getDoubleAttribute (kSecondsProperty[s]));
        else
            slots[(size_t) s].invalidate();
    }
    {
        const juce::ScopedLock lock (nameLock);
        referenceName = xml->getStringAttribute (kNameProperty);
        referenceNameVersion = slots[kReference].getVersion();
    }
    applyLatency();
}

// ------------------------------------------------------------------------------------ worker thread
std::uint64_t EQMatchProcessor::Signature::hash() const noexcept
{
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&h] (const void* p)
    {
        unsigned v;
        std::memcpy (&v, p, sizeof (v));
        h = (h ^ v) * 1099511628211ull;
    };
    mix (&source);
    mix (&reference);
    mix (&amount);
    mix (&smoothing);
    mix (&lowFreq);
    mix (&highFreq);
    mix (&maxGain);
    mix (&levelMatch);
    return h | 1u;
}

EQMatchProcessor::Signature EQMatchProcessor::currentSignature() const noexcept
{
    Signature s;
    s.source = slots[kSource].getVersion();
    s.reference = slots[kReference].getVersion();
    s.amount = amountPtr->load();
    s.smoothing = smoothPtr->load();
    s.lowFreq = lowPtr->load();
    s.highFreq = highPtr->load();
    s.maxGain = maxGainPtr->load();
    s.levelMatch = levelPtr->load() > 0.5f ? 1.0f : 0.0f;
    return s;
}

MatchSettings EQMatchProcessor::currentSettings() const noexcept
{
    MatchSettings m;
    m.amount = amountPtr->load();
    m.smoothing = smoothPtr->load();
    m.lowFreq = lowPtr->load();
    m.highFreq = highPtr->load();
    m.maxGain = maxGainPtr->load();
    m.levelMatch = levelPtr->load() > 0.5f;
    return m;
}

void EQMatchProcessor::service()
{
    const Signature now = currentSignature();
    if (! haveDesigned || ! (now == designed))
    {
        Curve a, b;
        const bool va = slots[kSource].read (a), vb = slots[kReference].read (b);
        computeCorrection (a, va, b, vb, currentSettings(), corr);
        for (size_t i = 0; i < (size_t) kBands; ++i)
            correction[i].store (corr[i], std::memory_order_relaxed);
        designed = now;
        haveDesigned = true;
        ++correctionVersion;
    }
    bool flat = true;
    for (float v : corr)
        flat = flat && std::abs (v) < 1.0e-4f;

    if (linearVersion != correctionVersion)
    {
        if (flat && linearFlat)
            linearVersion = correctionVersion;
        else if (engine.designLinear (corr))
        {
            linearVersion = correctionVersion;
            linearFlat = flat;
        }
    }
    if (minimumVersion != correctionVersion)
    {
        if (flat && minimumFlat)
            minimumVersion = correctionVersion;
        else if (engine.designMinimum (corr))
        {
            minimumVersion = correctionVersion;
            minimumFlat = flat;
        }
    }
    const bool done = linearVersion == correctionVersion && minimumVersion == correctionVersion;
    settledHash.store (done ? designed.hash() : 0);
}

bool EQMatchProcessor::isDesignSettled() const noexcept
{
    return settledHash.load() == currentSignature().hash() && engine.isIdle();
}

// ------------------------------------------------------------------------------------ audio thread
void EQMatchProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    worker.stopThread (10000);
    fs = sampleRate;
    const int phase = (int) std::lround (phasePtr->load());
    engine.prepare (fs, maxBlockSize, phase);
    latencies[kLinear].store (engine.getLinearLatency());
    latencies[kMinimum].store (engine.getMinimumLatency());
    for (auto& l : learners)
        l.prepare (fs);
    learnActive.fill (false);
    sincePublish.fill (0);
    publishPending.fill (false);
    outGain.prepare (fs, 20.0);
    outGain.setCurrent (dsp::dbToGain ((double) outGainPtr->load()));

    haveDesigned = false;
    linearFlat = minimumFlat = true;
    correctionVersion = linearVersion = minimumVersion = 0;
    settledHash.store (0);
    service(); // the first kernels are ready before the first block
    setLatencySamples (getLatencyFor (phase));
    worker.startThread();
}

void EQMatchProcessor::publish (int slot) noexcept
{
    const auto s = (size_t) slot;
    Curve c;
    if (! learners[s].getCurve (c))
        return;
    if (slots[s].publishAudio (c, learners[s].getSeconds()))
    {
        ownVersion[s] = slots[s].getVersion();
        publishedFrames[s] = learners[s].getFrames();
        sincePublish[s] = 0;
        publishPending[s] = false;
    }
    else
        publishPending[s] = true;
}

void EQMatchProcessor::learnBlock (int slot, bool want, const float* a, const float* b, int n, bool mono) noexcept
{
    const auto s = (size_t) slot;
    auto& learner = learners[s];
    if (! want)
    {
        if (learnActive[s])
        {
            learnActive[s] = false;
            if (learner.getFrames() != publishedFrames[s] || publishPending[s])
                publish (slot);
        }
        return;
    }
    if (! learnActive[s])
    {
        learnActive[s] = true;
        learner.resetRings();
        if (slots[s].getVersion() != ownVersion[s]) // the curve was replaced meanwhile: measure again from scratch
        {
            learner.reset();
            publishedFrames[s] = 0;
            ownVersion[s] = slots[s].getVersion();
        }
    }
    else if (slots[s].getVersion() != ownVersion[s])
    {
        learner.reset();
        publishedFrames[s] = 0;
        publishPending[s] = false;
        ownVersion[s] = slots[s].getVersion();
    }
    for (int i = 0; i < n; ++i)
    {
        float x = clean (a[i]), y = clean (b[i]);
        if (mono)
            x = y = 0.5f * (x + y);
        learner.push (x, y);
    }
    sincePublish[s] += n;
    if ((publishPending[s] || sincePublish[s] >= (int) (kPublishSeconds * fs)) && learner.getFrames() != publishedFrames[s])
        publish (slot);
}

void EQMatchProcessor::onHostReset() noexcept
{
    // FIR / convolver histories and the analysis rings only: kernels, learned curves and their sums are kept
    engine.reset();
    for (auto& l : learners)
        l.resetRings();
}

void EQMatchProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);
    const bool mono = isMonoOn();
    const int phase = (int) std::lround (phasePtr->load());

    float peakIn[2] = {};
    for (int i = 0; i < n; ++i)
    {
        float x = clean (left[i]), y = clean (right[i]);
        if (mono)
            x = y = 0.5f * (x + y);
        left[i] = x;
        right[i] = y;
        peakIn[0] = juce::jmax (peakIn[0], std::abs (x));
        peakIn[1] = juce::jmax (peakIn[1], std::abs (y));
    }

    // ---- learning (before the EQ); the reference listens to the sidechain when there is one
    const bool wantSource = learnSrcPtr->load() > 0.5f;
    const bool wantReference = ! wantSource && learnRefPtr->load() > 0.5f;
    learnBlock (kSource, wantSource, left, right, n, mono);
    if (isSidechainConnected() && buffer.getNumChannels() >= 4)
        learnBlock (kReference, wantReference, buffer.getReadPointer (2), buffer.getReadPointer (3), n, mono);
    else
        learnBlock (kReference, wantReference, left, right, n, mono);

    // ---- filter
    engine.process (left, right, n, phase);

    outGain.setTarget (dsp::dbToGain ((double) outGainPtr->load()));
    bool bad = false;
    float peakOut[2] = {};
    for (int i = 0; i < n; ++i)
    {
        const float g = (float) outGain.next();
        float x = left[i] * g;
        float y = mono ? x : right[i] * g;
        if (! std::isfinite (x) || ! std::isfinite (y))
        {
            bad = true;
            x = y = 0.0f;
        }
        x = juce::jlimit (-32.0f, 32.0f, x);
        y = juce::jlimit (-32.0f, 32.0f, y);
        left[i] = x;
        right[i] = y;
        peakOut[0] = juce::jmax (peakOut[0], std::abs (x));
        peakOut[1] = juce::jmax (peakOut[1], std::abs (y));
    }
    if (bad)
        engine.reset();

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
}
} // namespace ofx::eqmatch
