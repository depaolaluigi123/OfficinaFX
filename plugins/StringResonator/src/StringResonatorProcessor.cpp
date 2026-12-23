#include "StringResonatorProcessor.h"

#include "StringResonatorEditor.h"
#include "StringResonatorPresets.h"
#include "StringResonatorStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::stringresonator
{
using namespace core;

namespace
{
    constexpr double kGlideSeconds = 0.030;   // loop length glide on a note change
    constexpr double kParamSeconds = 0.020;   // decay, brightness, low cut, mode
    constexpr double kGainSeconds = 0.015;    // level and pan
    constexpr double kGateSeconds = 0.005;    // MIDI input gate
    constexpr double kPolaritySeconds = 0.010;
    constexpr double kWetTrim = 0.5;
    constexpr double kOutLimit = 32.0;
    constexpr double kLevelOffDb = -59.95;
    constexpr double kDetunePattern[kVoices] = { -1.0, 1.0, -0.6, 0.6, -0.3, 0.3 }; // symmetric, fixed per voice
    constexpr double kSqrt2 = 1.4142135623730951;

    juce::String levelText (float v, int) { return v <= (float) kLevelOffDb ? juce::String ("Off") : juce::String (v, 1) + " dB"; }
    float levelParse (const juce::String& t)
    {
        if (t.containsIgnoreCase ("off"))
            return -60.0f;
        return t.getFloatValue();
    }

    juce::String noteText (float v, int) { return StringResonatorProcessor::noteName ((int) std::lround (v)); }

    float noteParse (const juce::String& text)
    {
        const auto t = text.trim();
        if (t.isEmpty())
            return 0.0f;
        const auto c = juce::CharacterFunctions::toUpperCase (t[0]);
        if (c >= 'A' && c <= 'G')
        {
            static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 }; // A B C D E F G
            int semitone = base[c - 'A'];
            int i = 1;
            if (i < t.length() && (t[i] == '#' || t[i] == 'b'))
            {
                semitone += t[i] == '#' ? 1 : -1;
                ++i;
            }
            const int octave = t.substring (i).getIntValue();
            return (float) ((octave + 1) * 12 + semitone);
        }
        return t.getFloatValue();
    }

    juce::String decayText (float v, int) { return v < 1.0f ? juce::String ((int) std::lround (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s"; }
    float decayParse (const juce::String& text)
    {
        const auto t = text.trim().toLowerCase();
        const float v = t.getFloatValue();
        return t.endsWith ("ms") ? v * 0.001f : v;
    }
} // namespace

juce::String StringResonatorProcessor::noteName (int note)
{
    return juce::String (noteLetter (note)) + juce::String (note / 12 - 1);
}

juce::AudioProcessor::BusesProperties StringResonatorProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout StringResonatorProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Strings", "Comb" }, kStrings));
    l.add (makeChoice (ids::chord, "Chord", { "Custom", "Unison", "Octaves", "Fifths", "Major", "Minor", "Sus4", "Major 7", "Minor 7", "Dominant 7" }, kFifths));
    l.add (makeFloat (ids::root, "Root", linearRange (24.0f, 72.0f, 1.0f), 45.0f, {}, 0, noteText, noteParse));
    static const float defNote[kVoices] = { 45, 52, 57, 61, 64, 69 };
    static const float defLevel[kVoices] = { 0, -2, -3, -4, -5, -6 };
    static const float defPan[kVoices] = { -20, 20, -50, 50, -80, 80 };
    for (int k = 1; k <= kVoices; ++k)
    {
        const juce::String n (k);
        l.add (makeFloat (ids::note (k), ("Note " + n).toRawUTF8(), linearRange (24.0f, 96.0f, 1.0f), defNote[k - 1], {}, 0, noteText, noteParse));
        l.add (makeFloat (ids::level (k), ("Level " + n).toRawUTF8(), linearRange (-60.0f, 0.0f, 0.1f), defLevel[k - 1], {}, 1, levelText, levelParse));
        l.add (makeFloat (ids::pan (k), ("Pan " + n).toRawUTF8(), linearRange (-100.0f, 100.0f, 1.0f), defPan[k - 1], "%", 0));
    }
    l.add (makeBool (ids::midi, "MIDI", false));
    l.add (makeFloat (ids::decay, "Decay", logRange (0.05f, 20.0f), 2.0f, {}, 2, decayText, decayParse));
    l.add (makeFloat (ids::brightness, "Brightness", linearRange (0.0f, 100.0f, 1.0f), 60.0f, "%", 0));
    l.add (makeFloat (ids::detune, "Detune", linearRange (0.0f, 50.0f, 0.1f), 4.0f, "ct", 1));
    l.add (makeChoice (ids::polarity, "Polarity", { "Positive", "Negative" }, kPositive));
    l.add (makeFloat (ids::lowCut, "Low cut", logRange (20.0f, 1000.0f), 60.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::mix, "Mix", linearRange (0.0f, 100.0f, 1.0f), 40.0f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

StringResonatorProcessor::StringResonatorProcessor()
    : OfxProcessor (makeBuses(), "StringResonator", createLayout()),
      presets (apvts, "StringResonator", makeFactoryPresets())
{
    registerStrings();
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pMode = get (ids::mode);
    pChord = get (ids::chord);
    pRoot = get (ids::root);
    pMidi = get (ids::midi);
    pDecay = get (ids::decay);
    pBrightness = get (ids::brightness);
    pDetune = get (ids::detune);
    pPolarity = get (ids::polarity);
    pLowCut = get (ids::lowCut);
    pMix = get (ids::mix);
    pOutGain = get (ids::outGain);
    for (int k = 0; k < kVoices; ++k)
    {
        pNote[k] = get (ids::note (k + 1));
        pLevel[k] = get (ids::level (k + 1));
        pPan[k] = get (ids::pan (k + 1));
        shownNote[(size_t) k].store (45 + chordOffsets (kFifths)[k]);
        shownActive[(size_t) k].store (true);
    }
}

juce::AudioProcessorEditor* StringResonatorProcessor::createEditor()
{
    return new StringResonatorEditor (*this);
}

// ------------------------------------------------------------------------------------------ prepare
void StringResonatorProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    const int maxDelay = (int) std::ceil (fs / kMinHz) + 8;
    for (auto& v : voice)
        for (auto& l : v.line)
            l.prepare (maxDelay);

    auto coef = [this] (double seconds) { return 1.0 - std::exp (-(double) kTick / (seconds * fs)); };
    aGlide = coef (kGlideSeconds * 0.25); // exponential: about 4 time constants reach the new pitch in 30 ms
    aParam = coef (kParamSeconds);
    aGain = coef (kGainSeconds);
    aGate = coef (kGateSeconds);
    polStep = 1.0 / (kPolaritySeconds * fs);
    sMix.reset (fs, 0.02);
    sOut.reset (fs, 0.02);

    readParams();
    sMix.setCurrentAndTargetValue (P.mix);
    sOut.setCurrentAndTargetValue (P.outGain);
    monoState = P.mono;
    negCur = P.polarity == kNegative;
    resetDsp();
    for (auto& s : slots)
        s = Slot();
    slotStamp = 0;
    numEvents = nextEvent = 0;
    prepared = true;
}

void StringResonatorProcessor::resetLines() noexcept
{
    for (auto& v : voice)
    {
        v.line[0].reset();
        v.line[1].reset();
        v.clean = true;
    }
}

void StringResonatorProcessor::resetDsp() noexcept
{
    resetLines();
    for (auto& v : voice)
    {
        v.wasActive = false;
        for (int i = 0; i < 3; ++i)
            v.gPrev[i] = v.gNext[i] = 0.0;
        v.gateS = 1.0;
        v.peak = 0.0;
    }
    for (int c = 0; c < 2; ++c)
    {
        excHp[c].reset();
        excLp[c].reset();
        lowCut[c].reset();
    }
    needSnap = true;
    tickPhase = 0;
    polPhase = 0;
    polGate = 1.0;
    lowCutCoefLog = -1.0e9;
    excLpCoefHz = -1.0;
}

// ------------------------------------------------------------------------------------------ parameters
void StringResonatorProcessor::readParams() noexcept
{
    P.mode = (int) std::lround (pMode->load());
    P.chord = std::clamp ((int) std::lround (pChord->load()), 0, (int) kNumChords - 1);
    P.polarity = (int) std::lround (pPolarity->load());
    P.midi = pMidi->load() > 0.5f;
    P.mono = isMonoOn();
    P.root = std::round ((double) pRoot->load());
    for (int k = 0; k < kVoices; ++k)
    {
        P.note[k] = std::round ((double) pNote[k]->load());
        P.levelDb[k] = (double) pLevel[k]->load();
        P.pan[k] = (double) pPan[k]->load();
    }
    P.decay = std::clamp ((double) pDecay->load(), 0.05, 20.0);
    P.brightness = std::clamp ((double) pBrightness->load() * 0.01, 0.0, 1.0);
    P.detuneCents = std::clamp ((double) pDetune->load(), 0.0, 50.0);
    P.lowCut = std::clamp ((double) pLowCut->load(), 20.0, 1000.0);
    P.mix = std::clamp ((double) pMix->load() * 0.01, 0.0, 1.0);
    P.outGain = dsp::dbToGain ((double) pOutGain->load());
}

double StringResonatorProcessor::chordNote (int v) const noexcept
{
    if (P.chord == kCustom)
        return P.note[v];
    return std::clamp (P.root + (double) chordOffsets (P.chord)[v], kMinNote, kMaxNote);
}

// ------------------------------------------------------------------------------------------ MIDI
void StringResonatorProcessor::processMidi (const juce::MidiBuffer& midi) noexcept
{
    // events of a block that was not processed (bypassed) take effect now
    for (int i = nextEvent; i < numEvents; ++i)
        applyEvent (events[i]);
    numEvents = nextEvent = 0;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        Event e;
        e.pos = std::max (0, meta.samplePosition);
        e.note = m.getNoteNumber();
        if (m.isNoteOn())
            e.type = 0;
        else if (m.isNoteOff())
            e.type = 1;
        else if (m.isAllNotesOff())
            e.type = 2;
        else if (m.isAllSoundOff())
            e.type = 3;
        else
            continue;
        if (numEvents == kMaxEvents) // more than a block can hold: the older ones take effect at once
        {
            for (int i = 0; i < numEvents; ++i)
                applyEvent (events[i]);
            numEvents = 0;
        }
        events[numEvents++] = e;
    }
    nextEvent = 0;
}

void StringResonatorProcessor::applyEvent (const Event& e) noexcept
{
    auto find = [this] (int note) -> Slot*
    {
        for (auto& s : slots)
            if (s.note == note)
                return &s;
        return nullptr;
    };
    switch (e.type)
    {
        case 0:
        {
            Slot* s = find (e.note);
            if (s == nullptr)
                for (auto& c : slots) // a free slot
                    if (c.note < 0)
                    {
                        s = &c;
                        break;
                    }
            if (s == nullptr) // the oldest released string, otherwise the oldest held note
            {
                for (auto& c : slots)
                    if (! c.held && (s == nullptr || c.stamp < s->stamp))
                        s = &c;
                if (s == nullptr)
                    for (auto& c : slots)
                        if (s == nullptr || c.stamp < s->stamp)
                            s = &c;
            }
            s->note = e.note;
            s->held = true;
            s->stamp = ++slotStamp;
            break;
        }
        case 1:
            if (Slot* s = find (e.note))
                s->held = false;
            break;
        case 2:
            for (auto& s : slots)
                s.held = false;
            break;
        default:
            for (auto& s : slots)
                s = Slot();
            break;
    }
}

// ------------------------------------------------------------------------------------------ control rate
void StringResonatorProcessor::tick() noexcept
{
    const bool first = needSnap;
    const bool comb = P.mode == kComb;
    if (polPhase == 3)
        polPhase = 2;

    // smoothed global values
    const double decayT = std::log (comb ? std::min (P.decay, 2.0) : P.decay);
    const double brightT = comb ? 0.5 + 0.5 * P.brightness : P.brightness;
    const double exT = comb ? 0.0 : 1.0;
    const double lcT = std::log (P.lowCut);
    if (first)
    {
        decayS = decayT;
        brightS = brightT;
        exS = exT;
        lowCutS = lcT;
    }
    else
    {
        decayS += (decayT - decayS) * aParam;
        brightS += (brightT - brightS) * aParam;
        exS += (exT - exS) * aParam;
        lowCutS += (lcT - lowCutS) * aParam;
    }
    decayE = std::exp (decayS);
    const double fcAbs = std::min ({ 2000.0 * std::pow (9.0, brightS), 18000.0, 0.45 * fs });
    pBright = poleForCutoff (fs, fcAbs);

    if (std::abs (lowCutS - lowCutCoefLog) > 1.0e-4)
    {
        lowCutCoefLog = lowCutS;
        const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, std::exp (lowCutS), 0.7071067811865476);
        lowCut[0].setCoeffs (c);
        lowCut[1].setCoeffs (c);
    }
    if (excLpCoefHz < 0.0)
    {
        excLpCoefHz = std::min (8000.0, 0.45 * fs);
        const auto hp = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, 60.0, 0.7071067811865476);
        const auto lp = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, excLpCoefHz, 0.7071067811865476);
        for (int c = 0; c < 2; ++c)
        {
            excHp[c].setCoeffs (hp);
            excLp[c].setCoeffs (lp);
        }
    }

    if (polPhase == 0 && (P.polarity == kNegative) != negCur)
        polPhase = 1;

    bool anySlot = false;
    for (const auto& s : slots)
        anySlot = anySlot || s.note >= 0;
    const bool useSlots = P.midi && anySlot;

    for (int v = 0; v < kVoices; ++v)
    {
        auto& vo = voice[(size_t) v];
        bool act;
        double note, gateT;
        if (useSlots)
        {
            act = slots[(size_t) v].note >= 0;
            note = act ? (double) std::clamp (slots[(size_t) v].note, (int) kMinNote, (int) kMaxNote) : vo.noteCur;
            gateT = slots[(size_t) v].held ? 1.0 : 0.0;
        }
        else
        {
            act = true;
            note = chordNote (v);
            gateT = 1.0;
        }
        if (P.levelDb[v] <= kLevelOffDb)
            act = false;

        if (act)
        {
            const double target = note + P.detuneCents * kDetunePattern[v] * 0.01;
            if (first || (! vo.wasActive && vo.clean))
                vo.noteCur = target;
            else
            {
                vo.noteCur += (target - vo.noteCur) * aGlide;
                if (std::abs (target - vo.noteCur) < 1.0e-7)
                    vo.noteCur = target;
            }
        }
        vo.wasActive = act;

        // gains: level x balance, input gate
        double lvl = act ? dsp::dbToGain (P.levelDb[v]) : 0.0;
        double gl = 1.0, gr = 1.0;
        if (! P.mono)
        {
            const double th = (std::clamp (P.pan[v], -100.0, 100.0) * 0.01 + 1.0) * 0.7853981633974483;
            gl = kSqrt2 * std::cos (th);
            gr = kSqrt2 * std::sin (th);
        }
        const double tgt[2] = { lvl * gl, lvl * gr };
        vo.gateS = first ? gateT : vo.gateS + (gateT - vo.gateS) * aGate;
        for (int i = 0; i < 3; ++i)
        {
            vo.gPrev[i] = first ? 0.0 : vo.gNext[i];
            if (i < 2)
            {
                double nx = first ? tgt[i] : vo.gNext[i] + (tgt[i] - vo.gNext[i]) * aGain;
                if (tgt[i] == 0.0 && nx < 1.0e-6)
                    nx = 0.0;
                vo.gNext[i] = nx;
            }
            else
                vo.gNext[i] = vo.gateS;
            if (first)
                vo.gPrev[i] = vo.gNext[i];
        }

        const bool running = vo.gPrev[0] > 0.0 || vo.gPrev[1] > 0.0 || vo.gNext[0] > 0.0 || vo.gNext[1] > 0.0;
        if (running)
        {
            vo.clean = false;
            vo.design = designLoop (fs, noteToHz (vo.noteCur), negCur, decayE, pBright);
            vo.inGain = std::sqrt (std::max (1.0e-6, 1.0 - vo.design.gEff * vo.design.gEff));
        }
        else if (! vo.clean)
        {
            vo.line[0].reset();
            vo.line[1].reset();
            vo.clean = true;
        }
        shownNote[(size_t) v].store ((int) std::lround (note), std::memory_order_relaxed);
        shownActive[(size_t) v].store (act, std::memory_order_relaxed);
    }
    needSnap = false;
}

// ------------------------------------------------------------------------------------------ audio
void StringResonatorProcessor::onHostReset() noexcept
{
    if (! prepared)
        return;
    readParams();
    sMix.setCurrentAndTargetValue (P.mix);
    sOut.setCurrentAndTargetValue (P.outGain);
    monoState = P.mono;
    negCur = P.polarity == kNegative;
    resetDsp(); // string lines, gains, filters, tick/polarity state (held MIDI notes are kept)
}

void StringResonatorProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2 || ! prepared)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    readParams();
    if (needSnap) // first block after a reset: no ramp from the old values
    {
        sMix.setCurrentAndTargetValue (P.mix);
        sOut.setCurrentAndTargetValue (P.outGain);
    }
    sMix.setTargetValue (P.mix);
    sOut.setTargetValue (P.outGain);
    if (P.mono != monoState)
    {
        if (! P.mono) // the second channel has been idle: start it clean
            for (auto& v : voice)
                v.line[1].reset();
        excHp[1].reset();
        excLp[1].reset();
        lowCut[1].reset();
        monoState = P.mono;
    }

    peakIn[0] = peakIn[1] = peakOut[0] = peakOut[1] = 0.0;
    for (auto& v : voice)
        v.peak = 0.0;

    int pos = 0;
    while (pos < n)
    {
        while (nextEvent < numEvents && events[nextEvent].pos <= pos)
            applyEvent (events[nextEvent++]);
        int len = std::min (n - pos, kTick - tickPhase);
        if (nextEvent < numEvents)
            len = std::min (len, std::max (1, events[nextEvent].pos - pos));
        if (tickPhase == 0)
            tick();
        processSamples (left + pos, right + pos, len);
        tickPhase = (tickPhase + len) & (kTick - 1);
        pos += len;
    }
    while (nextEvent < numEvents)
        applyEvent (events[nextEvent++]);

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
    for (int v = 0; v < kVoices; ++v)
        meters.holdMax (kMeterVoice0 + v, (float) dsp::gainToDb (voice[(size_t) v].peak));
}

void StringResonatorProcessor::processSamples (float* left, float* right, int len) noexcept
{
    const bool mono = P.mono;
    const int nCh = mono ? 1 : 2;
    bool bad = false;

    for (int i = 0; i < len; ++i)
    {
        const double fr = (double) (tickPhase + i + 1) * (1.0 / (double) kTick);
        double in[2];
        in[0] = std::isfinite (left[i]) ? (double) left[i] : 0.0;
        in[1] = std::isfinite (right[i]) ? (double) right[i] : 0.0;
        peakIn[0] = std::max (peakIn[0], std::abs (in[0]));
        peakIn[1] = std::max (peakIn[1], std::abs (in[1]));
        if (mono)
            in[0] = in[1] = 0.5 * (in[0] + in[1]);

        double ex[2];
        for (int c = 0; c < nCh; ++c)
        {
            const double filtered = excLp[c].process (excHp[c].process (in[c]));
            ex[c] = in[c] + exS * (filtered - in[c]);
        }

        double wet[2] = { 0.0, 0.0 };
        for (auto& vo : voice)
        {
            if (vo.clean)
                continue;
            const double gl = vo.gPrev[0] + (vo.gNext[0] - vo.gPrev[0]) * fr;
            const double gr = vo.gPrev[1] + (vo.gNext[1] - vo.gPrev[1]) * fr;
            const double gate = (vo.gPrev[2] + (vo.gNext[2] - vo.gPrev[2]) * fr) * vo.inGain;
            const double s0 = vo.line[0].process (ex[0] * gate, vo.design);
            const double s1 = mono ? s0 : vo.line[1].process (ex[1] * gate, vo.design);
            wet[0] += gl * s0;
            wet[1] += gr * s1;
            vo.peak = std::max (vo.peak, std::max (std::abs (gl * s0), std::abs (gr * s1)));
        }

        // polarity switch: the wet signal goes down, lines are cleared, then comes back
        if (polPhase == 1)
        {
            polGate -= polStep;
            if (polGate <= 0.0)
            {
                polGate = 0.0;
                negCur = P.polarity == kNegative;
                resetLines();
                polPhase = 3;
            }
        }
        else if (polPhase == 2)
        {
            polGate += polStep;
            if (polGate >= 1.0)
            {
                polGate = 1.0;
                polPhase = 0;
            }
        }
        const double wetGain = kWetTrim * polGate;

        const double mixV = sMix.getNextValue();
        const double outV = sOut.getNextValue();
        double w[2];
        w[0] = lowCut[0].process (wet[0] * wetGain);
        w[1] = mono ? w[0] : lowCut[1].process (wet[1] * wetGain);
        double out[2];
        for (int c = 0; c < 2; ++c)
        {
            double y = (in[c] * (1.0 - mixV) + w[c] * mixV) * outV;
            if (! std::isfinite (y))
            {
                bad = true;
                y = 0.0;
            }
            out[c] = std::clamp (y, -kOutLimit, kOutLimit);
        }
        peakOut[0] = std::max (peakOut[0], std::abs (out[0]));
        peakOut[1] = std::max (peakOut[1], std::abs (out[1]));
        left[i] = (float) out[0];
        right[i] = (float) out[1];
    }

    if (bad)
    {
        resetDsp();
        for (int i = 0; i < len; ++i)
            left[i] = right[i] = 0.0f;
    }
}
} // namespace ofx::stringresonator
