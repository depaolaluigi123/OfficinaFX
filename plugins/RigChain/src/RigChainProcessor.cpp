// OfficinaFX Rig Chain - processor. GPLv3.
#include "RigChainProcessor.h"

#include "RigChainPresets.h"
#include "RigChainStrings.h"
#include "RigPedals.h"

#include <ofx/core/ParamHelpers.h>
#include <ofx/rig/KnobLaws.h>

namespace ofx::rigchain
{
namespace
{
core::OfxProcessor::APVTS::ParameterLayout createLayout()
{
    core::OfxProcessor::APVTS::ParameterLayout layout;
    juce::StringArray names;
    for (int t = 0; t < kNumPedalTypes; ++t)
        names.add (pedalInfo (t).name);
    const auto label = [] (int p) { return juce::String (p < kPlaces ? "Pre " : "Loop ") + juce::String (p % kPlaces + 1); };
    const auto addKnobs = [&] (int p, int from, int to)
    {
        for (int k = from; k < to; ++k)
            layout.add (core::makeFloat (ids::knob (p, k).toRawUTF8(), (label (p) + " Knob " + juce::String (k + 1)).toRawUTF8(),
                                         { 0.0f, 1.0f }, 0.5f, {}, 2));
    };
    const auto addPlace = [&] (int p, int knobs)
    {
        layout.add (core::makeChoice (ids::type (p).toRawUTF8(), (label (p) + " Type").toRawUTF8(), names, 0));
        layout.add (core::makeBool (ids::on (p).toRawUTF8(), (label (p) + " On").toRawUTF8(), true));
        addKnobs (p, 0, knobs);
    };
    // version 1 had 8 places and 6 knobs: its parameters come first, in their order, the newer ones after
    constexpr int oldKnobs = 6;
    for (int p = 0; p < kPositions; ++p)
        if (p % kPlaces < kDefaultPlaces)
            addPlace (p, oldKnobs);
    layout.add (core::makeBool (ids::ampOn, "Amp On", true));
    layout.add (rig::makeUnitKnob (ids::ampGain, "Amp Gain"));
    layout.add (rig::makeDbKnob (ids::ampBass, "Amp Bass"));
    layout.add (rig::makeDbKnob (ids::ampMid, "Amp Mid"));
    layout.add (rig::makeDbKnob (ids::ampTreble, "Amp Treble"));
    layout.add (rig::makeDbKnob (ids::ampLevel, "Amp Level"));
    layout.add (core::makeBool (ids::ampEqOn, "Amp EQ", false));
    for (int p = 0; p < kPositions; ++p)
        if (p % kPlaces < kDefaultPlaces)
            addKnobs (p, oldKnobs, kMaxKnobs);
    for (int p = 0; p < kPositions; ++p)
        if (p % kPlaces >= kDefaultPlaces)
            addPlace (p, kMaxKnobs);
    return layout;
}

bool isNamFile (const juce::File& f) { return f.hasFileExtension ("nam"); }
} // namespace

PedalData PedalData::ofType (int type)
{
    PedalData d { type > 0 && type < kNumPedalTypes ? type : Empty, true, {}, {} };
    const auto& info = pedalInfo (d.type);
    d.k.fill (0.5f);
    for (int i = 0; i < info.numKnobs; ++i)
        d.k[(size_t) i] = info.knobs[i].def;
    return d;
}

RigChainProcessor::RigChainProcessor()
    : OfxProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
                    "RigChain", createLayout()),
      presets (apvts, "RigChain", makeFactoryPresets())
{
    registerStrings();
    for (int p = 0; p < kPositions; ++p)
    {
        auto& place = places[(size_t) p];
        place.type = apvts.getRawParameterValue (ids::type (p));
        place.on = apvts.getRawParameterValue (ids::on (p));
        for (int k = 0; k < kMaxKnobs; ++k)
            place.k[(size_t) k] = apvts.getRawParameterValue (ids::knob (p, k));

        auto& nam = pedalNam[(size_t) p];
        slots[(size_t) p] = std::make_unique<PedalSlot> ([&nam] (int type) -> std::unique_ptr<Pedal>
        {
            if (type == NamPedal)
                return std::make_unique<rigchain::NamPedal> (nam);
            return createPedal (type);
        });
        nam.onChange = [this] { updateLatency(); };
    }
    amp = std::make_unique<PedalSlot> ([this] (int) -> std::unique_ptr<Pedal> { return std::make_unique<rigchain::NamPedal> (ampNam); });
    ampNam.onChange = [this] { updateLatency(); };
    cabNam.onChange = [this] { updateLatency(); };

    apvts.state.setProperty (ids::stateVersion, 2, nullptr);
    ampOn = apvts.getRawParameterValue (ids::ampOn);
    ampEqOn = apvts.getRawParameterValue (ids::ampEqOn);
    const char* names[5] = { ids::ampGain, ids::ampBass, ids::ampMid, ids::ampTreble, ids::ampLevel };
    for (size_t i = 0; i < 5; ++i)
        ampKnobs[i] = apvts.getRawParameterValue (names[i]);
    startTimerHz (10);
}

RigChainProcessor::~RigChainProcessor() { stopTimer(); }

// ---------------------------------------------------------------- audio
void RigChainProcessor::readKnobs (int position, float* k) const noexcept
{
    for (size_t i = 0; i < kMaxKnobs; ++i)
        k[i] = places[(size_t) position].k[i]->load();
}

void RigChainProcessor::readAmpKnobs (float* k) const noexcept
{
    for (size_t i = 0; i < 5; ++i)
        k[i] = ampKnobs[i]->load() * 0.1f;
    if (ampEqOn->load() <= 0.5f)
        k[1] = k[2] = k[3] = 0.5f; // the tone stack glides to flat and then switches itself off
}

void RigChainProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    // the models first: they are loaded at once, so the latencies are right from the first sample
    for (auto& n : pedalNam)
        n.prepare (sampleRate, maxBlockSize);
    ampNam.prepare (sampleRate, maxBlockSize);
    cabNam.prepare (sampleRate, maxBlockSize);
    cabIr.prepare (sampleRate, maxBlockSize);

    const auto tempo = dsp::readHostTempo (getPlayHead());
    float k[kMaxKnobs];
    for (int p = 0; p < kPositions; ++p)
    {
        readKnobs (p, k);
        slots[(size_t) p]->prepare (sampleRate, maxBlockSize, (int) places[(size_t) p].type->load(),
                                    places[(size_t) p].on->load() > 0.5f, k, tempo);
    }
    readAmpKnobs (k);
    amp->prepare (sampleRate, maxBlockSize, NamPedal, ampOn->load() > 0.5f, k, tempo);
    setLatencySamples (chainLatency());
}

void RigChainProcessor::onHostReset() noexcept
{
    for (auto& s : slots)
        s->reset();
    amp->reset();
    cabNam.reset();
    cabIr.reset();
}

void RigChainProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    const bool mono = isMonoOn();
    if (mono)
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (buffer.getMagnitude (1, 0, n)));

    const auto tempo = dsp::readHostTempo (getPlayHead());
    hostBpm.store (tempo.bpm, std::memory_order_relaxed);
    const bool offline = isNonRealtime();
    float k[kMaxKnobs];
    auto runSection = [&] (int first)
    {
        for (int p = first; p < first + kPlaces; ++p)
        {
            const auto& place = places[(size_t) p];
            auto& slot = *slots[(size_t) p];
            const int type = (int) place.type->load();
            if (type != Empty || slot.getType() != Empty) // an empty place has no knobs to read
                readKnobs (p, k);
            slot.process (l, r, n, type, place.on->load() > 0.5f, k, tempo, offline);
        }
    };
    runSection (0);
    readAmpKnobs (k);
    amp->process (l, r, n, NamPedal, ampOn->load() > 0.5f, k, tempo, offline);
    runSection (kPlaces);
    cabNam.process (l, r, n);
    cabIr.process (l, r, n);

    if (mono)
        std::copy (l, l + n, r);

    bool finite = true;
    for (int i = 0; i < n; ++i)
        finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
    if (! finite)
    {
        onHostReset();
        buffer.clear();
    }
    else
        for (int i = 0; i < n; ++i)
        {
            l[i] = rig::outputCeiling (l[i]);
            r[i] = rig::outputCeiling (r[i]);
        }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (buffer.getMagnitude (1, 0, n)));
}

// ---------------------------------------------------------------- latency
int RigChainProcessor::chainLatency() const noexcept
{
    int total = amp->getLatency() + cabNam.getLatency() + cabIr.getLatency();
    for (const auto& s : slots)
        total += s->getLatency();
    return total;
}

void RigChainProcessor::updateLatency()
{
    const int total = chainLatency();
    if (total != getLatencySamples())
        setLatencySamples (total);
}

// ---------------------------------------------------------------- chain editing
PedalData RigChainProcessor::getPedal (int position) const
{
    const auto& place = places[(size_t) position];
    PedalData d;
    d.type = juce::jlimit (0, kNumPedalTypes - 1, (int) place.type->load());
    d.on = place.on->load() > 0.5f;
    for (size_t i = 0; i < kMaxKnobs; ++i)
        d.k[i] = place.k[i]->load();
    d.file = getPedalFile (position);
    return d;
}

void RigChainProcessor::setParam (const juce::String& id, float realValue)
{
    auto* p = apvts.getParameter (id);
    const float v = p->convertTo0to1 (realValue);
    if (std::abs (v - p->getValue()) < 1.0e-7f)
        return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (v);
    p->endChangeGesture();
}

void RigChainProcessor::writePedal (int position, const PedalData& d)
{
    setPedalFile (position, d.file);
    for (int k = 0; k < kMaxKnobs; ++k)
        setParam (ids::knob (position, k), d.k[(size_t) k]);
    setParam (ids::on (position), d.on ? 1.0f : 0.0f);
    setParam (ids::type (position), (float) d.type);
}

void RigChainProcessor::setKnob (int position, int knob, float value01) { setParam (ids::knob (position, knob), value01); }

void RigChainProcessor::setEqBands (int position, int bands)
{
    bands = juce::jlimit (eq::kMinBands, eq::kBands, bands);
    const auto d = getPedal (position);
    if (! isSliderEq (d.type))
        return;
    const bool bass = d.type == BassEq;
    const auto s = eq::read (bass, d.k.data());
    if (bands == s.bands)
        return;

    std::array<int, eq::kBands> order {}; // the old bands by rising frequency: the user may have crossed them
    for (int b = 0; b < s.bands; ++b)
        order[(size_t) b] = b;
    std::stable_sort (order.begin(), order.begin() + s.bands, [&s] (int a, int b) { return s.hz[a] < s.hz[b]; });

    for (int b = 0; b < eq::kBands; ++b)
    {
        double g = 0.0;
        if (b < bands)
        {
            const double f = eq::defaultHz (bass, bands, b);
            int hi = 0;
            while (hi < s.bands && s.hz[order[(size_t) hi]] < f)
                ++hi;
            const int lo = juce::jmax (0, hi - 1);
            hi = juce::jmin (hi, s.bands - 1);
            const int a = order[(size_t) lo], z = order[(size_t) hi];
            const double t = s.hz[z] > s.hz[a] ? juce::jlimit (0.0, 1.0, std::log (f / s.hz[a]) / std::log (s.hz[z] / s.hz[a])) : 0.0;
            g = 0.1 * std::round (10.0 * (s.gain[a] + t * (s.gain[z] - s.gain[a])));
        }
        setKnob (position, eq::kFreq + b, 0.0f);
        setKnob (position, eq::kGain + b, eq::gainPosition (g));
    }
    setKnob (position, eq::kCount, (float) (bands - eq::kMinBands) / (float) (eq::kBands - eq::kMinBands));
}

void RigChainProcessor::writeSection (int first, const std::array<PedalData, kPlaces>& section)
{
    for (int i = 0; i < kPlaces; ++i)
        writePedal (first + i, section[(size_t) i]);
}

namespace
{
using Section = std::array<PedalData, kPlaces>;

int lastPedal (const Section& s)
{
    int last = -1;
    for (int i = 0; i < kPlaces; ++i)
        if (s[(size_t) i].type != Empty)
            last = i;
    return last;
}

int usedPlaces (const Section& s)
{
    int used = 0;
    for (int i = 0, last = lastPedal (s); i <= last; ++i)
        used += pedalWidth (s[(size_t) i].type);
    return used;
}

void removeAt (Section& s, int index)
{
    for (int i = index; i + 1 < kPlaces; ++i)
        s[(size_t) i] = s[(size_t) i + 1];
    s[kPlaces - 1] = {};
}

/** Inserts before `index` (at most right after the last pedal), pushing into the nearest hole.
    False (nothing changes) if the result would need more than `places`. */
bool insertAt (Section& s, int index, const PedalData& d, int places)
{
    index = juce::jmin (index, lastPedal (s) + 1, kPlaces - 1);
    const auto fits = [&] (const Section& candidate)
    {
        if (usedPlaces (candidate) > places)
            return false;
        s = candidate;
        return true;
    };
    for (int hole = index; hole < kPlaces; ++hole)
        if (s[(size_t) hole].type == Empty)
        {
            auto c = s;
            for (int i = hole; i > index; --i)
                c[(size_t) i] = c[(size_t) i - 1];
            c[(size_t) index] = d;
            if (fits (c))
                return true;
            break;
        }
    for (int hole = index; hole >= 0; --hole)
        if (s[(size_t) hole].type == Empty)
        {
            auto c = s;
            for (int i = hole; i < index; ++i)
                c[(size_t) i] = c[(size_t) i + 1];
            c[(size_t) index] = d;
            return fits (c);
        }
    return false;
}

Section readSection (const RigChainProcessor& p, int first)
{
    Section s;
    for (int i = 0; i < kPlaces; ++i)
        s[(size_t) i] = p.getPedal (first + i);
    return s;
}
} // namespace

int RigChainProcessor::getUsedPlaces (int section) const
{
    int last = -1, used = 0, pending = 0;
    for (int i = 0; i < kPlaces; ++i)
    {
        const int type = (int) places[(size_t) (section * kPlaces + i)].type->load();
        pending += pedalWidth (type);
        if (type != Empty)
        {
            last = i;
            used = pending;
        }
    }
    return last < 0 ? 0 : used;
}

int RigChainProcessor::getPlaces (int section) const
{
    const int stored = apvts.state.getProperty (ids::places (section), kDefaultPlaces);
    return juce::jmax (juce::jlimit (1, kPlaces, stored), getUsedPlaces (section));
}

bool RigChainProcessor::setPlaces (int section, int count)
{
    count = juce::jlimit (1, kPlaces, count);
    const auto s = readSection (*this, section * kPlaces);
    Section compact;
    int size = 0, needed = 0;
    for (const auto& d : s)
        if (d.type != Empty)
        {
            compact[(size_t) size++] = d;
            needed += pedalWidth (d.type);
        }
    if (needed > count)
        return false;
    if (usedPlaces (s) > count)
        writeSection (section * kPlaces, compact);
    apvts.state.setProperty (ids::places (section), count, nullptr);
    return true;
}

bool RigChainProcessor::insertPedal (int position, int type)
{
    const int section = position / kPlaces;
    auto s = readSection (*this, section * kPlaces);
    const auto d = PedalData::ofType (type);
    s[(size_t) (position % kPlaces)] = d;
    if (d.type != Empty && usedPlaces (s) > getPlaces (section))
        return false;
    writePedal (position, d);
    return true;
}

void RigChainProcessor::removePedal (int position)
{
    const int first = position < kPlaces ? 0 : kPlaces;
    auto s = readSection (*this, first);
    removeAt (s, position - first);
    writeSection (first, s);
}

bool RigChainProcessor::movePedal (int from, int to)
{
    if (from == to || getPedal (from).type == Empty)
        return false;
    const int a = from < kPlaces ? 0 : kPlaces, b = to < kPlaces ? 0 : kPlaces;
    auto source = readSection (*this, a);
    auto target = readSection (*this, b);
    const auto moved = source[(size_t) (from - a)];
    removeAt (source, from - a);
    if (a == b)
    {
        // the same pedals in another order need the same places
        if (! insertAt (source, to - b, moved, getPlaces (a / kPlaces)))
            return false;
        writeSection (a, source);
        return true;
    }
    if (! insertAt (target, to - b, moved, getPlaces (b / kPlaces)))
        return false;
    writeSection (a, source);
    writeSection (b, target);
    return true;
}

bool RigChainProcessor::movePedalBy (int position, int direction)
{
    const int other = position + direction;
    if (other < 0 || other >= kPositions || other / kPlaces != position / kPlaces)
        return false;
    const auto a = getPedal (position), b = getPedal (other);
    if (a.type == Empty || b.type == Empty)
        return false;
    writePedal (position, b);
    writePedal (other, a);
    return true;
}

bool RigChainProcessor::moveToOtherSection (int position)
{
    return movePedal (position, position < kPlaces ? kPositions - 1 : kPlaces - 1);
}

// ---------------------------------------------------------------- files
void RigChainProcessor::storeFile (const juce::Identifier& id, const juce::File& f)
{
    if (f == juce::File())
        apvts.state.removeProperty (id, nullptr);
    else
        apvts.state.setProperty (id, f.getFullPathName(), nullptr);
}

juce::File RigChainProcessor::storedFile (const juce::Identifier& id) const
{
    const auto path = apvts.state.getProperty (id).toString();
    return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

void RigChainProcessor::setPedalFile (int position, const juce::File& f)
{
    storeFile (ids::namFile (position), f);
    auto& slot = pedalNam[(size_t) position];
    if (slot.getFile() != f)
        slot.setFile (f);
}

void RigChainProcessor::setAmpFile (const juce::File& f)
{
    storeFile (ids::ampFile, f);
    ampNam.setFile (f);
}

void RigChainProcessor::setCabFile (const juce::File& f)
{
    storeFile (ids::cabFile, f);
    cabNam.setFile (isNamFile (f) ? f : juce::File());
    cabIr.setFile (isNamFile (f) ? juce::File() : f);
}

juce::File RigChainProcessor::getPedalFile (int position) const { return storedFile (ids::namFile (position)); }
juce::File RigChainProcessor::getAmpFile() const { return storedFile (ids::ampFile); }
juce::File RigChainProcessor::getCabFile() const { return storedFile (ids::cabFile); }

rig::SlotStatus RigChainProcessor::getCabFileStatus() const
{
    return isNamFile (getCabFile()) ? cabNam.getStatus() : cabIr.getStatus();
}

bool RigChainProcessor::waitUntilLoaded (int timeoutMs) const
{
    bool ok = ampNam.waitUntilLoaded (timeoutMs) && cabNam.waitUntilLoaded (timeoutMs) && cabIr.waitUntilLoaded (timeoutMs);
    for (const auto& n : pedalNam)
        ok = ok && n.waitUntilLoaded (timeoutMs);
    return ok;
}

void RigChainProcessor::syncFiles()
{
    for (int p = 0; p < kPositions; ++p)
    {
        const auto f = getPedalFile (p);
        if (pedalNam[(size_t) p].getFile() != f)
            pedalNam[(size_t) p].setFile (f);
    }
    if (ampNam.getFile() != getAmpFile())
        ampNam.setFile (getAmpFile());
    const auto cab = getCabFile();
    const auto wantedNam = isNamFile (cab) ? cab : juce::File();
    const auto wantedIr = isNamFile (cab) ? juce::File() : cab;
    if (cabNam.getFile() != wantedNam)
        cabNam.setFile (wantedNam);
    if (cabIr.getFile() != wantedIr)
        cabIr.setFile (wantedIr);
}

void RigChainProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    OfxProcessor::setStateInformation (data, sizeInBytes);
    if (! apvts.state.hasProperty (ids::stateVersion)) // a loaded state replaces the properties too
        migrateFromVersion1();
    // an Octaver saved before it had Mode and Oct +2 holds 0.5 in both: show what it did, Mono and no second octave
    for (int p = 0; p < kPositions; ++p)
        if ((int) places[(size_t) p].type->load() == Octaver && places[(size_t) p].k[5]->load() == 0.5f)
            for (int k : { 4, 5 })
                apvts.getParameter (ids::knob (p, k))->setValueNotifyingHost (0.0f);
    apvts.state.setProperty (ids::stateVersion, 2, nullptr);
    syncFiles();
}

void RigChainProcessor::migrateFromVersion1()
{
    const auto set = [this] (const juce::String& id, float value01)
    { apvts.getParameter (id)->setValueNotifyingHost (value01); };

    for (int p = 0; p < kPositions; ++p)
    {
        const int type = (int) places[(size_t) p].type->load();
        const auto defaults = PedalData::ofType (type);
        for (int k = 6; k < kMaxKnobs; ++k)
            set (ids::knob (p, k), defaults.k[(size_t) k]);
        const auto old = [this, p] (int k) { return places[(size_t) p].k[(size_t) k]->load(); };
        const auto put = [&] (int k, float real)
        { set (ids::knob (p, k), knobPosition (pedalInfo (type).knobs[k], real)); };

        if (type == Phaser) // the list was 4|6|8: the same number of stages in 2|4|6|8
            set (ids::knob (p, 3), (float) (juce::roundToInt (old (3) * 2.0f) + 1) / 3.0f);
        if (type == TrebleBooster)
            set (ids::knob (p, 3), 0.0f); // Standard, the only transistor there was
        if (type == Wah)
            set (ids::knob (p, 4), 0.0f); // Modern, the only voice there was
        if (type == Octaver)
            for (int k : { 3, 4, 5 }) // no octave up, and Mono: all there was
                set (ids::knob (p, k), 0.0f);
        else if (type == Delay)
        {
            // Off, 1/2, 1/4, 1/4D, 1/8, 1/8D, 1/8T, 1/16 -> tempo source and division
            static constexpr int division[8] = { 12, 15, 12, 13, 9, 10, 11, 6 };
            const int sync = juce::jlimit (0, 7, juce::roundToInt (old (1) * 7.0f));
            put (6, (float) division[sync]);
            put (1, sync == 0 ? 0.0f : 1.0f);
        }
        else if (type == GuitarSynth)
        {
            // the old voice: square waves, one low-pass of Q 2, the envelope of the picking
            put (3, 100.0f * std::pow (50.0f, old (3))); // old range 100..5000 Hz
            put (15, 3.0f); // Square
            put (16, 3.0f); // Square
            put (17, 0.0f); // Low-pass 12
            put (18, 0.0f);
            for (int k : { 6, 7, 10, 14 }) // detune, shape, sustain, LFO depth
                set (ids::knob (p, k), 0.0f);
            set (ids::knob (p, 8), std::log (4.0f) / std::log (24.0f)); // Q 2
            put (9, 1.0f);
            put (11, 10.0f);
            put (12, 8.0f);
            put (20, 1.0f); // Bass: the old detector reached down to the low E of a bass
        }
    }

    const bool eq = ampKnobs[1]->load() != 5.0f || ampKnobs[2]->load() != 5.0f || ampKnobs[3]->load() != 5.0f;
    set (ids::ampEqOn, eq ? 1.0f : 0.0f);
}
} // namespace ofx::rigchain
