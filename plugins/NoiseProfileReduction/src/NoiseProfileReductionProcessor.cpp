#include "NoiseProfileReductionProcessor.h"

#include "NoiseProfileReductionEditor.h"
#include "NoiseProfileReductionPresets.h"
#include "NoiseProfileReductionStrings.h"

namespace ofx::noiseprofilereduction
{
using namespace core;

namespace
{
    const char* const kSlotProperty[kNumSlots] = { "profileA", "profileB" };
    const char* const kSlotStepProperty[kNumSlots] = { "profileStepA", "profileStepB" };
    constexpr const char* kFileTag = "OfficinaProfile";
} // namespace

juce::AudioProcessor::BusesProperties NoiseProfileReductionProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout NoiseProfileReductionProcessor::createLayout()
{
    // Times: the first part of the travel covers the short values.
    auto time = [] (float max, float centre)
    {
        juce::NormalisableRange<float> r (0.0f, max, 1.0f);
        r.setSkewForCentre (centre);
        return r;
    };
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::threshold, "Threshold", linearRange (-50.0f, 50.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::reduction, "Reduction", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::attack, "Attack", time (1000.0f, 100.0f), 30.0f, "ms", 0));
    l.add (makeFloat (ids::release, "Release", time (5000.0f, 500.0f), 400.0f, "ms", 0));
    l.add (makeFloat (ids::shelfFreq, "High shelf frequency", logRange (400.0f, 20000.0f), 4000.0f, "Hz", 0));
    l.add (makeFloat (ids::shelfGain, "High shelf gain", linearRange (-50.0f, 50.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::shelfWidth, "High shelf width", logRange (0.5f, 8.0f), 2.0f, "oct", 1,
                      [] (float v, int) { return juce::String (v, 1) + " oct"; }));
    l.add (makeChoice (ids::resolution, "Resolution", { "Low", "Med", "High" }, 1));
    l.add (makeChoice (ids::source, "Noise profile",
                       { "Profile A", "Profile B", "White", "Pink", "Tape hiss", "Vinyl", "Ventilation", "Rumble", "Fan" },
                       kWhite));
    l.add (makeBool (ids::learn, "Learn", false));
    l.add (makeChoice (ids::monitor, "Output monitor", { "Result", "Removed" }, 0));
    l.add (makeChoice (ids::shapeMode, "Shape mode", { "Treble", "Curve" }, kShapeTreble));

    juce::StringArray types, slopes;
    for (auto* t : { "Bell", "Low shelf", "High shelf", "Low cut", "High cut", "Notch", "Band-pass", "Tilt shelf" })
        types.add (t);
    for (auto* t : { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "30 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct",
                     "96 dB/oct" })
        slopes.add (t);
    for (int k = 0; k < kCurvePoints; ++k)
    {
        const juce::String prefix = "Curve " + juce::String (k + 1) + " ";
        // default frequencies: 24 values spread over the audio range
        const float defaultFreq = (float) std::round (25.0 * std::pow (18000.0 / 25.0, (double) k / (kCurvePoints - 1)));
        auto name = [&] (const char* n) { return (prefix + n).toStdString(); };
        l.add (makeBool (ids::curve (k, ids::cpOn), name ("On").c_str(), false));
        l.add (makeChoice (ids::curve (k, ids::cpType), name ("Type").c_str(), types, kBell));
        l.add (makeFloat (ids::curve (k, ids::cpFreq), name ("Freq").c_str(), logRange (10.0f, 30000.0f), defaultFreq, {}, 0,
                          [] (float v, int) { return formatFrequency (v); }, parseFrequency));
        l.add (makeFloat (ids::curve (k, ids::cpGain), name ("Gain").c_str(), linearRange (-50.0f, 50.0f, 0.1f), 0.0f, "dB", 1));
        l.add (makeFloat (ids::curve (k, ids::cpQ), name ("Q").c_str(), logRange (0.025f, 40.0f), 1.0f, {}, 2,
                          [] (float v, int) { return juce::String (v, v < 0.1f ? 3 : 2); }));
        l.add (makeChoice (ids::curve (k, ids::cpSlope), name ("Slope").c_str(), slopes, 1));
    }
    return l;
}

NoiseProfileReductionProcessor::NoiseProfileReductionProcessor()
    : OfxProcessor (makeBuses(), "NoiseProfileReduction", createLayout()),
      presets (apvts, "NoiseProfileReduction", makeFactoryPresets())
{
    registerStrings();
    presets.setExcludedIds ({ "mono", "bypass", ids::learn });
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    thrPtr = raw (ids::threshold);
    redPtr = raw (ids::reduction);
    attPtr = raw (ids::attack);
    relPtr = raw (ids::release);
    shfPtr = raw (ids::shelfFreq);
    shgPtr = raw (ids::shelfGain);
    shwPtr = raw (ids::shelfWidth);
    modePtr = raw (ids::shapeMode);
    for (int k = 0; k < kCurvePoints; ++k)
        for (int p = 0; p < ids::kNumCurveParams; ++p)
            curvePtr[k][p] = raw (ids::curve (k, p));
    resPtr = raw (ids::resolution);
    srcPtr = raw (ids::source);
    learnPtr = raw (ids::learn);
    monPtr = raw (ids::monitor);
    setLatencySamples (latency); // the exact value for the sample rate is set in prepareDsp()
    startTimerHz (20);
}

NoiseProfileReductionProcessor::~NoiseProfileReductionProcessor()
{
    stopTimer();
}

juce::AudioProcessorEditor* NoiseProfileReductionProcessor::createEditor()
{
    return new NoiseProfileReductionEditor (*this);
}

// ------------------------------------------------------------------------------------ message thread
void NoiseProfileReductionProcessor::timerCallback()
{
    if (selectLearned.exchange (false))
        if (auto* p = apvts.getParameter (ids::source))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) kProfileA));
}

void NoiseProfileReductionProcessor::toggleLearn()
{
    auto* p = apvts.getParameter (ids::learn);
    const bool on = isLearnOn();
    if (! on && p->getValue() > 0.5f) // left on by a restored session: make it a new request
        p->setValueNotifyingHost (0.0f);
    learnArmed.store (true);
    p->setValueNotifyingHost (on ? 0.0f : 1.0f);
}

void NoiseProfileReductionProcessor::putProfile (int slot, const Profile& p)
{
    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        slots[slot] = p;
    }
    slotValid[(size_t) slot].store (p.valid());
    slotVersion.fetch_add (1);
}

juce::String NoiseProfileReductionProcessor::encode (const Profile& p)
{
    // levels in hundredths of dB, 16 bit
    juce::MemoryBlock block ((size_t) p.count * 2);
    auto* out = static_cast<juce::uint8*> (block.getData());
    for (int i = 0; i < p.count; ++i)
    {
        const auto v = (juce::uint16) (juce::int16) juce::roundToInt (juce::jlimit (-320.0f, 320.0f, p.db[(size_t) i]) * 100.0f);
        out[2 * i] = (juce::uint8) (v & 255);
        out[2 * i + 1] = (juce::uint8) (v >> 8);
    }
    return juce::Base64::toBase64 (block.getData(), block.getSize());
}

bool NoiseProfileReductionProcessor::decode (const juce::String& text, double hzPerPoint, Profile& p)
{
    juce::MemoryOutputStream stream;
    if (! (hzPerPoint > 0.01 && hzPerPoint < 10000.0) || ! juce::Base64::convertFromBase64 (stream, text))
        return false;
    const int count = (int) (stream.getDataSize() / 2);
    if (count < 2 || count > kMaxBins)
        return false;
    const auto* in = static_cast<const juce::uint8*> (stream.getData());
    for (int i = 0; i < count; ++i)
        p.db[(size_t) i] = 0.01f * (float) (juce::int16) (juce::uint16) (in[2 * i] | (in[2 * i + 1] << 8));
    p.count = count;
    p.hzPerPoint = (float) hzPerPoint;
    return true;
}

bool NoiseProfileReductionProcessor::saveProfile (int slot, const juce::File& file) const
{
    if (! hasProfile (slot))
        return false;
    auto copy = std::make_unique<Profile>();
    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        *copy = slots[slot];
    }
    juce::XmlElement xml (kFileTag);
    xml.setAttribute ("hzPerPoint", (double) copy->hzPerPoint);
    xml.setAttribute ("levels", encode (*copy));
    return xml.writeTo (file);
}

bool NoiseProfileReductionProcessor::loadProfile (int slot, const juce::File& file)
{
    const auto xml = juce::parseXML (file);
    auto p = std::make_unique<Profile>();
    if (xml == nullptr || ! xml->hasTagName (kFileTag)
        || ! decode (xml->getStringAttribute ("levels"), xml->getDoubleAttribute ("hzPerPoint"), *p))
        return false;
    putProfile (slot, *p);
    return true;
}

void NoiseProfileReductionProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    auto copy = std::make_unique<Profile>();
    for (int i = 0; i < kNumSlots; ++i)
    {
        {
            const juce::SpinLock::ScopedLockType lock (slotLock);
            *copy = slots[i];
        }
        state.removeProperty (kSlotProperty[i], nullptr);
        state.removeProperty (kSlotStepProperty[i], nullptr);
        if (copy->valid())
        {
            state.setProperty (kSlotProperty[i], encode (*copy), nullptr);
            state.setProperty (kSlotStepProperty[i], (double) copy->hzPerPoint, nullptr);
        }
    }
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("ofxVersion", kStateVersion);
        xml->setAttribute ("scale", kStateScale); // built-in profiles sit 33 dB higher than before (scale 1)
        copyXmlToBinary (*xml, dest);
    }
}

void NoiseProfileReductionProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    learnArmed.store (false); // a session saved with Learn on must not overwrite its profile when it opens
    OfxProcessor::setStateInformation (data, size);
    if (auto* param = apvts.getParameter (ids::threshold)) // a value stored outside the range (older sessions: -20..100) is clamped
    {
        const float v = thrPtr->load(), c = juce::jlimit (-50.0f, 50.0f, v);
        if (c != v)
            param->setValueNotifyingHost (param->convertTo0to1 (c));
    }
    for (int i = 0; i < kNumSlots; ++i)
    {
        auto p = std::make_unique<Profile>();
        if (! decode (xml->getStringAttribute (kSlotProperty[i]), xml->getDoubleAttribute (kSlotStepProperty[i]), *p))
            p->count = 0;
        putProfile (i, *p);
    }

    // A session without the marker was written when the built-in profiles were 33 dB lower: keep its sound.
    if (! xml->hasAttribute ("scale"))
    {
        const int source = juce::jlimit (0, (int) kNumSources - 1, (int) std::lround (srcPtr->load()));
        bool builtIn = source >= kNumSlots;
        if (! builtIn)
        {
            const juce::SpinLock::ScopedLockType lock (slotLock);
            builtIn = ! slots[source].valid();
        }
        if (builtIn)
            if (auto* param = apvts.getParameter (ids::threshold))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) juce::jlimit (-50.0, 50.0, (double) thrPtr->load() - kBuiltInOffsetDb)));
    }
}

// ------------------------------------------------------------------------------------ audio thread
void NoiseProfileReductionProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    latency = latencyFor (fs);
    const int shift = rateShift (fs);
    for (int r = 0; r < kNumRes; ++r)
    {
        tables[r].prepare (r, fs);
        for (auto& ch : engines)
            ch[r].prepare (frameOrder (r, shift));
        learners[r].prepare (frameOrder (r, shift));
    }
    const int size = juce::nextPowerOfTwo (latency + 1);
    historyMask = size - 1;
    historyPos = 0;
    for (auto& h : history)
        h.assign ((size_t) size, 0.0f);

    active = juce::jlimit (0, kNumRes - 1, (int) std::lround (resPtr->load()));
    incoming = -1;
    learning = false;
    seenSource = seenRes[0] = seenRes[1] = -1;
    seenVersion = slotVersion.load() - 1;
    CurveBand bands[kCurvePoints];
    readCurve (bands);
    curveGrid.update (bands);
    sinceCurve = 1 << 20;
    updateTables (readSettings()); // the analyzer shows the profile before any audio
    setLatencySamples (latency);
}

void NoiseProfileReductionProcessor::readCurve (CurveBand* bands) const noexcept
{
    for (int k = 0; k < kCurvePoints; ++k)
    {
        const auto& a = curvePtr[k];
        auto& b = bands[k];
        b.on = a[ids::cpOn]->load() > 0.5f;
        b.type = juce::jlimit (0, kNumCurveTypes - 1, (int) std::lround (a[ids::cpType]->load()));
        b.freq = (double) a[ids::cpFreq]->load();
        b.gainDb = (double) a[ids::cpGain]->load();
        b.q = (double) a[ids::cpQ]->load();
        b.slope = juce::jlimit (0, kNumCurveSlopes - 1, (int) std::lround (a[ids::cpSlope]->load()));
    }
}

Settings NoiseProfileReductionProcessor::readSettings() const noexcept
{
    Settings s;
    s.threshold = thrPtr->load();
    s.reduction = redPtr->load();
    s.attackMs = attPtr->load();
    s.releaseMs = relPtr->load();
    s.shelfFreq = shfPtr->load();
    s.shelfGain = shgPtr->load();
    s.shelfWidth = std::round ((double) shwPtr->load() * 1000.0) / 1000.0; // 2.0 stays exactly 2.0
    s.curveMode = modePtr->load() > 0.5f ? 1.0 : 0.0;
    return s;
}

void NoiseProfileReductionProcessor::updateTables (const Settings& s) noexcept
{
    const int selected = juce::jlimit (0, (int) kNumSources - 1, (int) std::lround (srcPtr->load()));
    if (forcedSource >= 0 && selected != forcedOver)
        forcedSource = -1;
    const int source = forcedSource >= 0 ? forcedSource : selected;

    bool profileChanged = source != seenSource;
    const unsigned version = slotVersion.load();
    if (source < kNumSlots && (profileChanged || version != seenVersion))
    {
        const juce::SpinLock::ScopedTryLockType lock (slotLock);
        if (! lock.isLocked())
            return; // next block
        current = slots[source];
        seenVersion = version;
        profileChanged = true;
    }
    seenSource = source;

    // The curve is recomputed at most once every 256 samples; what is still different is applied later (the
    // last change is never lost, because the comparison is repeated at every block).
    bool curveChanged = false;
    if (sinceCurve >= 256)
    {
        CurveBand bands[kCurvePoints];
        readCurve (bands);
        if (curveGrid.differs (bands))
        {
            curveChanged = curveGrid.update (bands);
            sinceCurve = 0;
        }
    }

    const bool settingsChanged = std::memcmp (&s, &tableSettings, sizeof (Settings)) != 0 || (curveChanged && curveIsOn (s));
    tableSettings = s;
    const int inUse[2] = { active, incoming };
    for (int i = 0; i < 2; ++i)
    {
        const int r = inUse[i];
        if (r >= 0)
        {
            const bool fresh = r != seenRes[0] && r != seenRes[1];
            if (profileChanged || fresh)
                tables[r].setProfile (current, source, fs);
            if (profileChanged || fresh || settingsChanged)
            {
                tables[r].setThreshold (s, curveGrid, fs);
                if (i == 0 || incoming < 0)
                    for (int p = 0; p < kPoints; ++p)
                    {
                        const auto& t = tables[r];
                        const double hz = AnalyzerData::frequency (p), x = juce::jmin (hz * t.frame / fs, t.bins - 1.001);
                        const int k = (int) x;
                        const double db = t.profileDb[(size_t) k] + (x - k) * (t.profileDb[(size_t) k + 1] - t.profileDb[(size_t) k]);
                        analyzer.profile[(size_t) p].store ((float) (db + s.threshold + shapeDb (s, curveGrid, hz)));
                    }
            }
        }
    }
    seenRes[0] = active;
    seenRes[1] = incoming;
}

void NoiseProfileReductionProcessor::captureProfile() noexcept
{
    sinceCapture = 0;
    const auto& learner = learners[learnRes];
    if (learner.getFrames() == 0)
        return; // nothing was played: keep the old profile
    const auto& t = tables[learnRes];
    auto level = [&] (int k) { return learner.mean (juce::jlimit (0, t.bins - 1, k)) / t.zeroPower; };
    for (int k = 0; k < t.bins; ++k)
    {
        // light smoothing: a short capture is an average of a few frames only
        const double p = 0.25 * level (k - 1) + 0.5 * level (k) + 0.25 * level (k + 1);
        learned.db[(size_t) k] = (float) juce::jmax (kFloorDb, 10.0 * std::log10 (p + 1.0e-30));
    }
    learned.count = t.bins;
    learned.hzPerPoint = (float) (fs / t.frame);
    learnedPending = true;
    storeLearned();
}

void NoiseProfileReductionProcessor::storeLearned() noexcept
{
    {
        const juce::SpinLock::ScopedTryLockType lock (slotLock);
        if (! lock.isLocked())
            return; // next block
        slots[learnSlot] = learned;
    }
    slotValid[(size_t) learnSlot].store (true);
    slotVersion.fetch_add (1);
    learnedPending = false;
    const int selected = (int) std::lround (srcPtr->load());
    if (selected >= kNumSlots && forcedSource < 0) // a built-in profile was selected: switch to the learned one
    {
        forcedSource = learnSlot;
        forcedOver = selected;
        selectLearned.store (true);
    }
}

void NoiseProfileReductionProcessor::publish (int channel, const double* power, const double* gain, const Table& t) noexcept
{
    for (int p = 0; p < kPoints; ++p)
    {
        double in = 0.0, out = 0.0;
        for (int k = t.lo[(size_t) p]; k <= t.hi[(size_t) p]; ++k)
        {
            in += power[k];
            out += power[k] * gain[k] * gain[k];
        }
        const double scale = 0.5 / (t.zeroPower * (t.hi[(size_t) p] - t.lo[(size_t) p] + 1));
        if (channel == 0)
        {
            pointIn[(size_t) p] = in * scale;
            pointOut[(size_t) p] = out * scale;
        }
        else
        {
            analyzer.input[(size_t) p].store ((float) (10.0 * std::log10 (pointIn[(size_t) p] + in * scale + 1.0e-16)),
                                              std::memory_order_relaxed);
            analyzer.output[(size_t) p].store ((float) (10.0 * std::log10 (pointOut[(size_t) p] + out * scale + 1.0e-16)),
                                               std::memory_order_relaxed);
        }
    }
    if (channel == 1)
        analyzer.frames.fetch_add (1);
}

void NoiseProfileReductionProcessor::onHostReset() noexcept
{
    // Audio history only: analysis frames in flight, engine trackers / gains, the delay history and a running
    // resolution change. Learned profiles, slots, learners and the analyzer publication are kept.
    for (auto& ch : engines)
        for (auto& e : ch)
            e.reset();
    for (auto& h : history)
        std::fill (h.begin(), h.end(), 0.0f);
    historyPos = 0;
    active = juce::jlimit (0, kNumRes - 1, (int) std::lround (resPtr->load()));
    incoming = -1;
    warmUp = 0;
    fade = 0;
    seenRes[0] = seenRes[1] = -1; // the tables of the resolution in use are rebuilt at the next block
}

void NoiseProfileReductionProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;
    float* out[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
    const bool mono = isMonoOn();
    const bool difference = monPtr->load() > 0.5f;

    // ---- learn switch
    bool wantLearn = learnPtr->load() > 0.5f;
    if (! learnArmed.load())
    {
        if (! wantLearn)
            learnArmed.store (true);
        wantLearn = false;
    }
    if (wantLearn && ! learning)
    {
        learning = true;
        const int selected = (int) std::lround (srcPtr->load());
        learnSlot = forcedSource >= 0 ? forcedSource : selected < kNumSlots ? selected : kProfileA;
        learnRes = juce::jlimit (0, kNumRes - 1, (int) std::lround (resPtr->load()));
        learners[learnRes].start();
        sinceCapture = 0;
    }
    else if (! wantLearn && learning)
    {
        learning = false;
        captureProfile();
    }
    if (learnedPending)
        storeLearned();

    // ---- resolution: the new engine runs silently until it is settled, then it is faded in
    const int wanted = juce::jlimit (0, kNumRes - 1, (int) std::lround (resPtr->load()));
    if (wanted != active && incoming < 0)
    {
        incoming = wanted;
        for (auto& ch : engines)
            ch[incoming].reset();
        warmUp = 8192 << rateShift (fs);
        fade = 0;
    }

    const Settings s = readSettings();
    updateTables (s);

    float peak[2] = {}, removedPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float in[2] = { out[0][i], out[1][i] };
        for (auto& x : in)
            if (! std::isfinite (x))
                x = 0.0f;
        if (mono)
            in[0] = in[1] = 0.5f * (in[0] + in[1]);

        if (learning)
            learners[learnRes].process (in[0], in[1]);

        historyPos = (historyPos + 1) & historyMask;
        float wet[2], dry[2];
        for (int c = 0; c < 2; ++c)
        {
            auto& h = history[c];
            h[(size_t) historyPos] = in[c];
            dry[c] = h[(size_t) ((historyPos - latency) & historyMask)];
            // shorter frames get their input later, so that every resolution has the same latency
            auto run = [&] (int r, bool show)
            {
                const auto& t = tables[r];
                return engines[c][r].process (h[(size_t) ((historyPos - (latency - t.frame)) & historyMask)], t, s, fs, learning,
                                              [&] (const double* pw, const double* g) { if (show) publish (c, pw, g, t); });
            };
            wet[c] = run (active, true);
            if (incoming >= 0)
            {
                const float next = run (incoming, false);
                if (warmUp <= 0)
                    wet[c] += (next - wet[c]) * ((float) fade / (float) kFade);
            }
        }
        if (incoming >= 0)
        {
            if (warmUp > 0)
                --warmUp;
            else if (++fade > kFade)
            {
                active = incoming;
                incoming = -1;
            }
        }

        for (int c = 0; c < 2; ++c)
        {
            const float removed = dry[c] - wet[c];
            removedPeak = juce::jmax (removedPeak, std::abs (removed));
            float y = difference ? removed : wet[c];
            y = std::isfinite (y) ? juce::jlimit (-16.0f, 16.0f, y) : 0.0f;
            out[c][i] = y;
        }
        if (mono)
            out[1][i] = out[0][i];
        for (int c = 0; c < 2; ++c)
            peak[c] = juce::jmax (peak[c], std::abs (out[c][i]));
    }
    // The profile is kept up to date while learning: the host may stop calling the plugin (transport stopped)
    // before Learn is switched off, and the session may be saved then.
    if (learning && (sinceCapture += n) >= (int) (0.05 * fs))
        captureProfile();

    sinceCurve = juce::jmin (sinceCurve + n, 1 << 20);

    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
    meters.holdMax (kMeterRemoved, (float) dsp::gainToDb (removedPeak));
}
} // namespace ofx::noiseprofilereduction
