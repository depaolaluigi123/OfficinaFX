#include "ImpulseResponseLoaderProcessor.h"

#include "ImpulseResponseLoaderEditor.h"
#include "ImpulseResponseLoaderIds.h"
#include "ImpulseResponseLoaderPresets.h"
#include "ImpulseResponseLoaderStrings.h"

#include <ofx/dsp/Math.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>

namespace ofx::impulseresponseloader
{
using namespace core;
using namespace ofx::dsp;

namespace
{
    constexpr const char* kPathProperty[2] = { "slotAPath", "slotBPath" };

    TextFn unitText (int decimals, const char* unit)
    {
        const juce::String u (unit);
        return [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; };
    }

    // transparent below +24 dBFS; above it the level approaches +30 dBFS asymptotically (keeps the output bounded)
    inline float safetyLimit (float x) noexcept
    {
        const float a = std::abs (x);
        return a <= 16.0f ? x : std::copysign (16.0f + 16.0f * std::tanh ((a - 16.0f) * (1.0f / 16.0f)), x);
    }

    SourceIr decodeFile (const juce::File& file)
    {
        SourceIr ir;
        juce::AudioFormatManager manager;
        manager.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (manager.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
            return ir;
        const int length = (int) std::min<juce::int64> (reader->lengthInSamples, 1 << 22);
        const int channels = (int) std::min<unsigned int> (reader->numChannels, 4u);
        juce::AudioBuffer<float> buffer (channels, length);
        if (! reader->read (&buffer, 0, length, 0, true, channels > 1))
            return ir;
        ir.sampleRate = reader->sampleRate;
        for (int c = 0; c < channels; ++c)
            ir.channels.emplace_back (buffer.getReadPointer (c), buffer.getReadPointer (c) + length);
        return ir;
    }
} // namespace

class ImpulseResponseLoaderProcessor::Builder : public juce::Thread
{
public:
    explicit Builder (ImpulseResponseLoaderProcessor& p) : juce::Thread ("ImpulseResponseLoader builder"), owner (p) {}
    void run() override { owner.builderLoop (*this); }

private:
    ImpulseResponseLoaderProcessor& owner;
};

bool ImpulseResponseLoaderProcessor::BuildKey::operator== (const BuildKey& o) const noexcept
{
    return source[0] == o.source[0] && source[1] == o.source[1] && path[0] == o.path[0] && path[1] == o.path[1]
           && injected[0] == o.injected[0] && injected[1] == o.injected[1] && fs == o.fs && format == o.format
           && start == o.start && length == o.length && stretch == o.stretch && reverse == o.reverse
           && normalize == o.normalize;
}

juce::AudioProcessor::BusesProperties ImpulseResponseLoaderProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ImpulseResponseLoaderProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto hz = [] (float v, int) { return formatFrequency (v); };
    const auto pct = unitText (0, "%");
    const auto db1 = unitText (1, "dB");
    const juce::StringArray sources { "None", "File", "Small room", "Large hall", "Plate", "Cabinet 1x12", "Cabinet 4x12",
                                      "Cabinet 2x10" };

    layout.add (makeChoice (i::sourceA, "Source A", sources, kSourceSmallRoom));
    layout.add (makeChoice (i::sourceB, "Source B", sources, kSourceNone));
    layout.add (makeFloat (i::crossfadeAB, "A/B Crossfade", linearRange (0.0f, 100.0f, 0.1f), 0.0f, {}, 0, pct));
    layout.add (makeChoice (i::irFormat, "IR Format", { "Auto", "Mono", "Stereo", "True stereo" }, kFormatAuto));
    layout.add (makeFloat (i::inGain, "Input Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::preDelay, "Pre-delay", juce::NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.4f), 0.0f, {}, 1,
                           ms, parseMilliseconds));
    layout.add (makeFloat (i::irStart, "IR Start", juce::NormalisableRange<float> (0.0f, 1000.0f, 0.1f, 0.5f), 0.0f, {}, 1, ms,
                           parseMilliseconds));
    layout.add (makeFloat (i::irLength, "IR Length", linearRange (1.0f, 100.0f, 0.1f), 100.0f, {}, 0, pct));
    layout.add (makeFloat (i::stretch, "Stretch", linearRange (50.0f, 200.0f, 0.1f), 100.0f, {}, 0, pct));
    layout.add (makeBool (i::reverse, "Reverse", false));
    layout.add (makeBool (i::normalize, "Normalize", true));
    layout.add (makeBool (i::phaseInvL, "Invert Phase L", false));
    layout.add (makeBool (i::phaseInvR, "Invert Phase R", false));
    layout.add (makeFloat (i::lowFreq, "Low Freq", logRange (40.0f, 800.0f), 150.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::lowGain, "Low Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::lowQ, "Low Q", logRange (0.3f, 2.0f), 0.71f, {}, 2));
    layout.add (makeFloat (i::midFreq, "Mid Freq", logRange (200.0f, 8000.0f), 1000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::midGain, "Mid Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::midQ, "Mid Q", logRange (0.3f, 8.0f), 1.0f, {}, 2));
    layout.add (makeFloat (i::highFreq, "High Freq", logRange (1500.0f, 16000.0f), 6000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::highGain, "High Gain", linearRange (-18.0f, 18.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::highQ, "High Q", logRange (0.3f, 2.0f), 0.71f, {}, 2));
    layout.add (makeFloat (i::delayL, "Delay L", linearRange (0.0f, 20.0f, 0.01f), 0.0f, {}, 2, ms, parseMilliseconds));
    layout.add (makeFloat (i::delayR, "Delay R", linearRange (0.0f, 20.0f, 0.01f), 0.0f, {}, 2, ms, parseMilliseconds));
    layout.add (makeFloat (i::lowCut, "Low Cut", logRange (20.0f, 1000.0f), 20.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::highCut, "High Cut", logRange (1000.0f, 20000.0f), 20000.0f, {}, 0, hz, parseFrequency));
    layout.add (makeFloat (i::dryGain, "Dry Gain", linearRange (-60.0f, 12.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::wetGain, "Wet Gain", linearRange (-60.0f, 12.0f, 0.1f), 0.0f, {}, 1, db1));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 30.0f, {}, 0, pct));
    layout.add (makeFloat (i::outGain, "Output Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, db1));
    return layout;
}

void ImpulseResponseLoaderProcessor::VarDelay::prepare (int maxSamples)
{
    int size = 16;
    while (size < maxSamples + 4)
        size <<= 1;
    buf.assign ((size_t) size, 0.0f);
    mask = size - 1;
    clear();
}

void ImpulseResponseLoaderProcessor::VarDelay::clear() noexcept
{
    std::fill (buf.begin(), buf.end(), 0.0f);
    w = 0;
    cur = 0.0f;
}

float ImpulseResponseLoaderProcessor::VarDelay::process (float x, float target) noexcept
{
    buf[(size_t) w] = x;
    cur += std::clamp (target - cur, -0.05f, 0.05f);
    const int i = (int) cur;
    const float f = cur - (float) i;
    const float y = buf[(size_t) ((w - i) & mask)] * (1.0f - f) + (f > 0.0f ? buf[(size_t) ((w - i - 1) & mask)] * f : 0.0f);
    w = (w + 1) & mask;
    return y;
}

ImpulseResponseLoaderProcessor::ImpulseResponseLoaderProcessor()
    : OfxProcessor (makeBuses(), "ImpulseResponseLoader", createLayout()),
      presets (apvts, "ImpulseResponseLoader", makeFactoryPresets())
{
    registerStrings();
#define X(n) raw.n = apvts.getRawParameterValue (ids::n);
    X (sourceA) X (sourceB) X (crossfadeAB) X (irFormat) X (inGain) X (preDelay) X (irStart) X (irLength) X (stretch)
    X (reverse) X (normalize) X (phaseInvL) X (phaseInvR) X (lowFreq) X (lowGain) X (lowQ) X (midFreq) X (midGain)
    X (midQ) X (highFreq) X (highGain) X (highQ) X (delayL) X (delayR) X (lowCut) X (highCut) X (dryGain) X (wetGain)
    X (mix) X (outGain)
#undef X
    monoP = apvts.getRawParameterValue (suite_ids::mono);
    for (auto& r : retired)
        r.store (nullptr);
    builder = std::make_unique<Builder> (*this);
    builder->startThread();
}

ImpulseResponseLoaderProcessor::~ImpulseResponseLoaderProcessor()
{
    builder->stopThread (10000);
    clearEngines();
}

juce::AudioProcessorEditor* ImpulseResponseLoaderProcessor::createEditor()
{
    return new ImpulseResponseLoaderEditor (*this);
}

void ImpulseResponseLoaderProcessor::clearEngines()
{
    delete pending.exchange (nullptr);
    delete current;
    delete fading;
    current = fading = nullptr;
    for (auto& r : retired)
        delete r.exchange (nullptr);
}

void ImpulseResponseLoaderProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    clearEngines();
    fs = sampleRate;
    blockMax = std::max (1, maxBlockSize);
    for (auto& s : scratch)
        s.assign ((size_t) blockMax, 0.0f);
    for (int c = 0; c < 2; ++c)
    {
        pre[c].prepare ((int) (sampleRate * 0.5) + 8);
        dly[c].prepare ((int) (sampleRate * 0.02) + 8);
        eq[c] = {};
    }
    filtersValid = false;
    smoothInit = false;
    fadeLen = std::max (1, (int) (sampleRate * 0.03));
    {
        const juce::ScopedLock sl (lock);
        built = false;
    }
    hostRate.store (sampleRate);
    wakeNow = true;
    builder->notify();
}

void ImpulseResponseLoaderProcessor::onHostReset() noexcept
{
    // Transport stop: forget the audio played so far (the convolution tails, the delay lines and the
    // filter states), so that the next start does not replay it. The IRs and the settings stay.
    for (auto* set : { current, fading })
        if (set != nullptr)
            for (int k = 0; k < 2; ++k)
                if (set->has[k])
                    set->eng[k].reset();
    for (int c = 0; c < 2; ++c)
    {
        // the delay times (cur) are kept: only the stored audio goes
        std::fill (pre[c].buf.begin(), pre[c].buf.end(), 0.0f);
        std::fill (dly[c].buf.begin(), dly[c].buf.end(), 0.0f);
        for (auto* f : { &eq[c].ls, &eq[c].pk, &eq[c].hs, &eq[c].hp, &eq[c].lp })
            f->reset();
    }
}

void ImpulseResponseLoaderProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    {
        const juce::ScopedLock sl (lock);
        for (int s = 0; s < 2; ++s)
            apvts.state.setProperty (kPathProperty[s], filePath[s], nullptr);
    }
    OfxProcessor::getStateInformation (destData);
}

void ImpulseResponseLoaderProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    OfxProcessor::setStateInformation (data, sizeInBytes);
    {
        const juce::ScopedLock sl (lock);
        for (int s = 0; s < 2; ++s)
            filePath[s] = apvts.state.getProperty (kPathProperty[s]).toString();
    }
    wakeNow = true;
    builder->notify();
}

void ImpulseResponseLoaderProcessor::setSlotFile (int slot, const juce::File& file)
{
    slot = juce::jlimit (0, 1, slot);
    {
        const juce::ScopedLock sl (lock);
        filePath[slot] = file.getFullPathName();
        injectedSerial[slot] = 0;
    }
    if (auto* p = apvts.getParameter (slot == 0 ? ids::sourceA : ids::sourceB))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) kSourceFile));
    wakeNow = true;
    builder->notify();
}

juce::File ImpulseResponseLoaderProcessor::getSlotFile (int slot) const
{
    const juce::ScopedLock sl (lock);
    const auto& p = filePath[juce::jlimit (0, 1, slot)];
    return p.isEmpty() ? juce::File() : juce::File (p);
}

SlotInfo ImpulseResponseLoaderProcessor::getSlotInfo (int slot) const
{
    const juce::ScopedLock sl (lock);
    return info[juce::jlimit (0, 1, slot)];
}

void ImpulseResponseLoaderProcessor::setImpulseResponseBuffer (int slot, const std::vector<std::vector<float>>& channels, double sampleRate)
{
    slot = juce::jlimit (0, 1, slot);
    {
        const juce::ScopedLock sl (lock);
        injected[slot].channels = channels;
        injected[slot].sampleRate = sampleRate;
        injectedSerial[slot] += 1;
    }
    if (auto* p = apvts.getParameter (slot == 0 ? ids::sourceA : ids::sourceB))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) kSourceFile));
    wakeNow = true;
    builder->notify();
}

void ImpulseResponseLoaderProcessor::setFileLoader (std::function<SourceIr (const juce::File&)> fn)
{
    const juce::ScopedLock sl (lock);
    loader = std::move (fn);
}

bool ImpulseResponseLoaderProcessor::waitUntilIdle (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    for (;;)
    {
        {
            const juce::ScopedLock sl (lock);
            if (built && ! busy.load() && makeKey() == builtKey)
                return true;
        }
        if (juce::Time::getMillisecondCounter() > end)
            return false;
        builder->notify();
        juce::Thread::sleep (4);
    }
}

ImpulseResponseLoaderProcessor::BuildKey ImpulseResponseLoaderProcessor::makeKey() const
{
    BuildKey k;
    k.source[0] = (int) raw.sourceA->load();
    k.source[1] = (int) raw.sourceB->load();
    {
        const juce::ScopedLock sl (lock);
        for (int s = 0; s < 2; ++s)
        {
            k.path[s] = k.source[s] == kSourceFile ? filePath[s] : juce::String();
            k.injected[s] = k.source[s] == kSourceFile ? injectedSerial[s] : 0;
        }
    }
    k.fs = hostRate.load();
    k.format = (int) raw.irFormat->load();
    k.start = raw.irStart->load();
    k.length = raw.irLength->load();
    k.stretch = raw.stretch->load();
    k.reverse = raw.reverse->load() > 0.5f;
    k.normalize = raw.normalize->load() > 0.5f;
    return k;
}

SourceIr ImpulseResponseLoaderProcessor::obtainSource (int slot, const BuildKey& key, int& status, juce::String& name)
{
    status = kStatusEmpty;
    name = {};
    const int src = key.source[slot];
    if (src == kSourceNone)
        return {};
    if (src != kSourceFile)
    {
        status = kStatusOk;
        return generateIr (src, key.fs);
    }

    if (key.injected[slot] > 0)
    {
        const juce::ScopedLock sl (lock);
        name = "memory";
        status = kStatusOk;
        return injected[slot];
    }
    if (key.path[slot].isEmpty())
        return {};
    const juce::File file (key.path[slot]);
    name = file.getFileName();
    std::function<SourceIr (const juce::File&)> custom;
    {
        const juce::ScopedLock sl (lock);
        custom = loader;
    }
    if (custom == nullptr && ! file.existsAsFile())
    {
        status = kStatusMissing;
        return {};
    }
    SourceIr ir = custom != nullptr ? custom (file) : decodeFile (file);
    status = ir.empty() ? kStatusUnreadable : kStatusOk;
    return ir;
}

void ImpulseResponseLoaderProcessor::publish (EngineSet* set)
{
    delete pending.exchange (set);
}

void ImpulseResponseLoaderProcessor::builderLoop (Builder& t)
{
    BuildKey lastSeen;
    bool haveSeen = false;
    SourceIr cache[2];
    BuildKey cacheKey;
    bool cacheValid[2] = { false, false };
    int cacheStatus[2] = {};
    juce::String cacheName[2];

    while (! t.threadShouldExit())
    {
        t.wait (40);
        for (auto& r : retired)
            delete r.exchange (nullptr);

        const BuildKey key = makeKey();
        if (key.fs <= 0.0)
            continue;
        {
            const juce::ScopedLock sl (lock);
            if (built && key == builtKey)
            {
                haveSeen = false;
                continue;
            }
        }
        const bool force = wakeNow.exchange (false);
        if (! force && ! (haveSeen && key == lastSeen))
        {
            lastSeen = key;
            haveSeen = true;
            continue;
        }
        haveSeen = false;
        busy = true;

        auto set = std::make_unique<EngineSet>();
        SlotInfo newInfo[2];
        for (int s = 0; s < 2 && ! t.threadShouldExit(); ++s)
        {
            const bool same = cacheValid[s] && cacheKey.source[s] == key.source[s] && cacheKey.path[s] == key.path[s]
                              && cacheKey.injected[s] == key.injected[s] && cacheKey.fs == key.fs;
            if (! same)
            {
                cache[s] = obtainSource (s, key, cacheStatus[s], cacheName[s]);
                cacheKey.source[s] = key.source[s];
                cacheKey.path[s] = key.path[s];
                cacheKey.injected[s] = key.injected[s];
                cacheKey.fs = key.fs;
                cacheValid[s] = true;
            }
            newInfo[s].status = cacheStatus[s];
            newInfo[s].name = cacheName[s];
            if (cache[s].empty())
                continue;
            IrEdit edit;
            edit.format = key.format;
            edit.startMs = key.start;
            edit.lengthPercent = key.length;
            edit.stretchPercent = key.stretch;
            edit.reverse = key.reverse;
            edit.normalize = key.normalize;
            Kernels kernels = buildKernels (cache[s], edit, key.fs);
            bool any = false;
            size_t len = 0;
            for (const auto& v : kernels)
            {
                any = any || ! v.empty();
                len = std::max (len, v.size());
            }
            if (! any)
                continue;
            newInfo[s].envelope = peakEnvelope (kernels, 256);
            newInfo[s].seconds = (double) len / key.fs;
            set->eng[s].build (kernels);
            set->has[s] = true;
        }
        if (const int d = buildDelayMs.load(); d > 0)
            juce::Thread::sleep (d);
        if (t.threadShouldExit())
        {
            busy = false;
            break;
        }
        publish (set.release());
        {
            const juce::ScopedLock sl (lock);
            info[0] = newInfo[0];
            info[1] = newInfo[1];
            builtKey = key;
            built = true;
        }
        busy = false;
    }
}

void ImpulseResponseLoaderProcessor::updateFilters (double rate)
{
    const float v[9] = { raw.lowFreq->load(), raw.lowGain->load(), raw.lowQ->load(), raw.midFreq->load(),
                         raw.midGain->load(), raw.midQ->load(), raw.highFreq->load(), raw.highGain->load(),
                         raw.highQ->load() };
    const float cuts[2] = { raw.lowCut->load(), raw.highCut->load() };
    bool changed = ! filtersValid;
    for (int i = 0; i < 9; ++i)
        changed = changed || v[i] != lastEq[i];
    changed = changed || cuts[0] != lastCut[0] || cuts[1] != lastCut[1];
    if (! changed)
        return;
    std::copy (v, v + 9, lastEq);
    lastCut[0] = cuts[0];
    lastCut[1] = cuts[1];
    filtersValid = true;
    eqOn[0] = std::abs (v[1]) > 0.01f;
    eqOn[1] = std::abs (v[4]) > 0.01f;
    eqOn[2] = std::abs (v[7]) > 0.01f;
    hpOn = cuts[0] > 21.0f;
    lpOn = cuts[1] < 19900.0f;
    const auto ls = makeBiquadCoeffs (BiquadType::LowShelf, rate, v[0], v[2], v[1]);
    const auto pk = makeBiquadCoeffs (BiquadType::Peak, rate, v[3], v[5], v[4]);
    const auto hs = makeBiquadCoeffs (BiquadType::HighShelf, rate, v[6], v[8], v[7]);
    const auto hp = makeBiquadCoeffs (BiquadType::HighPass, rate, cuts[0], 0.7071);
    const auto lp = makeBiquadCoeffs (BiquadType::LowPass, rate, cuts[1], 0.7071);
    for (auto& e : eq)
    {
        e.ls.setCoeffs (ls);
        e.pk.setCoeffs (pk);
        e.hs.setCoeffs (hs);
        e.hp.setCoeffs (hp);
        e.lp.setCoeffs (lp);
    }
}

void ImpulseResponseLoaderProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int total = buffer.getNumSamples();
    if (total == 0 || buffer.getNumChannels() < 2)
        return;

    auto retire = [this] (EngineSet* s) -> bool
    {
        for (auto& r : retired)
        {
            EngineSet* expected = nullptr;
            if (r.compare_exchange_strong (expected, s))
                return true;
        }
        return false;
    };

    if (pending.load (std::memory_order_acquire) != nullptr)
    {
        bool room = false;
        for (auto& r : retired)
            room = room || r.load() == nullptr;
        if (room)
            if (auto* p = pending.exchange (nullptr))
            {
                if (fading != nullptr)
                    retire (fading);
                fading = current;
                current = p;
                fadePos = 0;
                if (fading == nullptr)
                    fadePos = fadeLen;
            }
    }

    updateFilters (fs);

    const bool mono = monoP->load() > 0.5f;
    const float cf = raw.crossfadeAB->load() * 0.01f;
    const float mixV = raw.mix->load() * 0.01f;
    const float tIn = (float) dbToGain (raw.inGain->load());
    const float tDry = (float) dbToGain (raw.dryGain->load()) * (1.0f - mixV);
    const float tWet = (float) dbToGain (raw.wetGain->load()) * mixV;
    const float tOut = (float) dbToGain (raw.outGain->load());
    const float preT = raw.preDelay->load() * 0.001f * (float) fs;
    const float dlT[2] = { raw.delayL->load() * 0.001f * (float) fs, raw.delayR->load() * 0.001f * (float) fs };
    const float sgn[2] = { raw.phaseInvL->load() > 0.5f ? -1.0f : 1.0f, raw.phaseInvR->load() > 0.5f ? -1.0f : 1.0f };

    auto weights = [cf] (const EngineSet* s, float& a, float& b)
    {
        a = b = 0.0f;
        if (s == nullptr)
            return;
        if (s->has[0] && s->has[1])
            a = 1.0f - cf, b = cf;
        else if (s->has[0])
            a = 1.0f;
        else if (s->has[1])
            b = 1.0f;
    };
    float tA = 0, tB = 0, oA = 0, oB = 0;
    weights (current, tA, tB);
    weights (fading, oA, oB);
    if (! smoothInit)
    {
        gIn = tIn;
        gDry = tDry;
        gWet = tWet;
        gOut = tOut;
        wA = tA;
        wB = tB;
        smoothInit = true;
    }

    float inPeak[2] = { 0, 0 }, outPeak[2] = { 0, 0 };

    for (int start = 0; start < total; start += blockMax)
    {
        const int n = std::min (blockMax, total - start);
        float* chL = buffer.getWritePointer (0) + start;
        float* chR = buffer.getWritePointer (1) + start;
        float *inL = scratch[0].data(), *inR = scratch[1].data(), *aL = scratch[2].data(), *aR = scratch[3].data(),
              *bL = scratch[4].data(), *bR = scratch[5].data(), *oaL = scratch[6].data(), *oaR = scratch[7].data(),
              *obL = scratch[8].data(), *obR = scratch[9].data(), *dL = scratch[10].data(), *dR = scratch[11].data();

        const float stepIn = (tIn - gIn) / (float) n;
        float g = gIn;
        for (int i = 0; i < n; ++i)
        {
            float l = chL[i], r = chR[i];
            if (mono)
                l = r = 0.5f * (l + r);
            inPeak[0] = std::max (inPeak[0], std::abs (l));
            inPeak[1] = std::max (inPeak[1], std::abs (r));
            dL[i] = l;
            dR[i] = r;
            g += stepIn;
            inL[i] = pre[0].process (l * g, preT);
            inR[i] = pre[1].process (r * g, preT);
        }
        gIn = tIn;

        auto run = [&] (EngineSet* s, float* l0, float* r0, float* l1, float* r1)
        {
            if (s != nullptr && s->has[0])
                s->eng[0].process (inL, inR, l0, r0, n);
            if (s != nullptr && s->has[1])
                s->eng[1].process (inL, inR, l1, r1, n);
        };
        run (current, aL, aR, bL, bR);
        if (fading != nullptr)
            run (fading, oaL, oaR, obL, obR);

        const float stepA = (tA - wA) / (float) n, stepB = (tB - wB) / (float) n;
        float ca = wA, cb = wB;
        const float stepDry = (tDry - gDry) / (float) n, stepWet = (tWet - gWet) / (float) n,
                    stepOut = (tOut - gOut) / (float) n;
        float cDry = gDry, cWet = gWet, cOut = gOut;
        for (int i = 0; i < n; ++i)
        {
            ca += stepA;
            cb += stepB;
            float wl = 0.0f, wr = 0.0f;
            if (current != nullptr)
            {
                if (current->has[0])
                    wl += ca * aL[i], wr += ca * aR[i];
                if (current->has[1])
                    wl += cb * bL[i], wr += cb * bR[i];
            }
            if (fading != nullptr)
            {
                float ol = 0.0f, orr = 0.0f;
                if (fading->has[0])
                    ol += oA * oaL[i], orr += oA * oaR[i];
                if (fading->has[1])
                    ol += oB * obL[i], orr += oB * obR[i];
                const float x = std::min (1.0f, (float) (fadePos + i) / (float) fadeLen);
                wl = ol * (1.0f - x) + wl * x;
                wr = orr * (1.0f - x) + wr * x;
            }
            double yl = wl, yr = wr;
            if (eqOn[0])
                yl = eq[0].ls.process (yl), yr = eq[1].ls.process (yr);
            if (eqOn[1])
                yl = eq[0].pk.process (yl), yr = eq[1].pk.process (yr);
            if (eqOn[2])
                yl = eq[0].hs.process (yl), yr = eq[1].hs.process (yr);
            if (hpOn)
                yl = eq[0].hp.process (yl), yr = eq[1].hp.process (yr);
            if (lpOn)
                yl = eq[0].lp.process (yl), yr = eq[1].lp.process (yr);
            const float fl = dly[0].process ((float) yl * sgn[0], dlT[0]);
            const float fr = dly[1].process ((float) yr * sgn[1], dlT[1]);
            cDry += stepDry;
            cWet += stepWet;
            cOut += stepOut;
            float ol = (dL[i] * cDry + fl * cWet) * cOut;
            float orr = (dR[i] * cDry + fr * cWet) * cOut;
            if (mono)
                ol = orr = 0.5f * (ol + orr);
            if (! std::isfinite (ol))
                ol = 0.0f;
            if (! std::isfinite (orr))
                orr = 0.0f;
            ol = safetyLimit (ol);
            orr = safetyLimit (orr);
            chL[i] = ol;
            chR[i] = orr;
            outPeak[0] = std::max (outPeak[0], std::abs (ol));
            outPeak[1] = std::max (outPeak[1], std::abs (orr));
        }
        wA = tA;
        wB = tB;
        gDry = tDry;
        gWet = tWet;
        gOut = tOut;
        if (fading != nullptr)
        {
            fadePos += n;
            if (fadePos >= fadeLen && retire (fading))
                fading = nullptr;
        }
    }

    meters.holdMax (kMeterInL, (float) gainToDb (inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (outPeak[1]));
}
} // namespace ofx::impulseresponseloader
