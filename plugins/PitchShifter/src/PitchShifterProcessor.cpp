#include "PitchShifterProcessor.h"

#include "PitchShifterEditor.h"
#include "PitchShifterPresets.h"
#include "PitchShifterStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::pitchshifter
{
using namespace core;

juce::AudioProcessor::BusesProperties PitchShifterProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PitchShifterProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    layout.add (makeChoice (ids::mode, "Mode", { "Shift", "Harmony" }, kShift));
    layout.add (makeChoice (ids::quality, "Quality", { "Low latency", "High quality" }, kHighQuality));
    layout.add (makeBool (ids::formant, "Preserve formant", false));
    layout.add (makeFloat (ids::formantShift, "Formant shift", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "st", 1));
    layout.add (makeFloat (ids::semitones, "Semitones", linearRange (-24.0f, 24.0f, 1.0f), 0.0f, "st", 0));
    layout.add (makeFloat (ids::cents, "Cents", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "ct", 0));
    layout.add (makeFloat (ids::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    layout.add (makeBool (ids::direct, "Direct on", true));
    layout.add (makeFloat (ids::directLevel, "Direct level", linearRange (-60.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (ids::directPan, "Direct pan", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    layout.add (makeFloat (ids::directDelay, "Direct delay", linearRange (0.0f, 500.0f, 0.1f), 0.0f, "ms", 1));
    layout.add (makeFloat (ids::animation, "Animation", linearRange (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    layout.add (makeBool (ids::link, "Link voice gains", false));
    layout.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));

    // Declared off, so that a session or user preset saved without it keeps its sound; the constructor turns
    // it on for a new instance.
    layout.add (makeBool (ids::followScale, "Follow scale", false));
    layout.add (makeChoice (ids::scaleKey, "Scale key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    layout.add (makeChoice (ids::scaleType, "Scale",
                            { "Major", "Minor", "Harmonic minor", "Melodic minor", "Dorian", "Phrygian", "Lydian",
                              "Mixolydian", "Locrian", "Major pentatonic", "Minor pentatonic", "Blues" }, 0));

    static const int defPitch[ids::kVoices] = { 4, 7, -5, 12, -12, 9 };
    static const float defPan[ids::kVoices] = { -60, 60, -30, 30, -80, 80 };
    for (int k = 1; k <= ids::kVoices; ++k)
    {
        const auto n = juce::String (k);
        layout.add (makeBool (ids::voice (ids::vOn, k), ("Voice " + n + " on").toRawUTF8(), k <= 2));
        layout.add (makeFloat (ids::voice (ids::vLevel, k), ("Voice " + n + " level").toRawUTF8(), linearRange (-60.0f, 12.0f, 0.1f), -3.0f, "dB", 1));
        layout.add (makeFloat (ids::voice (ids::vPan, k), ("Voice " + n + " pan").toRawUTF8(), linearRange (-100.0f, 100.0f, 1.0f), defPan[k - 1], "%", 0));
        layout.add (makeFloat (ids::voice (ids::vDelay, k), ("Voice " + n + " delay").toRawUTF8(), linearRange (0.0f, 500.0f, 0.1f), 0.0f, "ms", 1));
        layout.add (makeFloat (ids::voice (ids::vPitch, k), ("Voice " + n + " pitch").toRawUTF8(), linearRange (-24.0f, 24.0f, 1.0f), (float) defPitch[k - 1], "st", 0));
        layout.add (makeFloat (ids::voice (ids::vCents, k), ("Voice " + n + " cents").toRawUTF8(), linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "ct", 0));
        layout.add (makeFloat (ids::voice (ids::vFormant, k), ("Voice " + n + " formant").toRawUTF8(), linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "st", 1));
    }
    return layout;
}

PitchShifterProcessor::PitchShifterProcessor()
    : OfxProcessor (makeBuses(), "PitchShifter", createLayout()),
      presets (apvts, "PitchShifter", makeFactoryPresets())
{
    registerStrings();
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pMode = get (ids::mode); pQuality = get (ids::quality); pFormant = get (ids::formant);
    pFormantShift = get (ids::formantShift); pSemis = get (ids::semitones); pCents = get (ids::cents);
    pMix = get (ids::mix); pDirect = get (ids::direct); pDirectLevel = get (ids::directLevel);
    pDirectPan = get (ids::directPan); pDirectDelay = get (ids::directDelay); pAnimation = get (ids::animation);
    pLink = get (ids::link); pOutGain = get (ids::outGain);
    for (int k = 1; k <= ids::kVoices; ++k)
        for (int f = 0; f < ids::kVoiceFields; ++f)
            pVoice[(size_t) k - 1][(size_t) f] = get (ids::voice ((ids::VoiceField) f, k));
    pFollow = get (ids::followScale); pKey = get (ids::scaleKey); pScale = get (ids::scaleType);
    apvts.getParameter (ids::followScale)->setValueNotifyingHost (1.0f);
    apvts.addParameterListener (ids::quality, this);
}


PitchShifterProcessor::~PitchShifterProcessor()
{
    apvts.removeParameterListener (ids::quality, this);
}

juce::AudioProcessorEditor* PitchShifterProcessor::createEditor()
{
    return new PitchShifterEditor (*this);
}

void PitchShifterProcessor::parameterChanged (const juce::String&, float value)
{
    const int lat = latencyFor ((int) std::lround (value));
    if (juce::MessageManager::existsAndIsCurrentThread())
        setLatencySamples (lat);
    else
        pendingLatency.store (lat);
}

void PitchShifterProcessor::applyPendingLatency()
{
    const int lat = pendingLatency.exchange (-1);
    if (lat >= 0)
        setLatencySamples (lat);
}

void PitchShifterProcessor::resetAll() noexcept
{
    for (auto& s : shift)
        s.reset();
    for (auto& v : voices)
    {
        v.sh.reset();
        v.line.reset();
        v.active = false;
    }
    for (auto& d : dryLine)
        d.reset();
    tracker.reset();
    snapGlide = true;
}

void PitchShifterProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    const int order = (int) std::ceil (std::log2 (sampleRate * 0.04));
    const double grain = std::max (256.0, std::floor (0.046 * sampleRate));
    for (auto& s : shift)
    {
        s.gran.prepare (sampleRate, dsp::PitchShifter::Mode::Granular);
        s.pv.prepare (sampleRate, order);
    }
    for (size_t i = 0; i < voices.size(); ++i)
    {
        auto& v = voices[i];
        v.sh.gran.prepare (sampleRate, dsp::PitchShifter::Mode::Granular);
        v.sh.pv.prepare (sampleRate, order);
        v.line.prepare ((int) (0.53 * sampleRate));
        v.rng = 2463534242u + (uint32_t) i * 7919u;
        v.countdown = 0;
        v.a1 = v.a2 = v.t1 = v.t2 = 0.0f;
    }
    tracker.prepare (sampleRate);
    latencyHq = shift[0].pv.getLatencySamples();
    latencyLow = (int) (grain * 0.5) + 2; // the granular read tap sits 2 samples behind its nominal position
    for (auto& d : dryLine)
        d.prepare (latencyHq + (int) (0.53 * sampleRate) + 16);
    curQuality = (int) std::lround (pQuality->load());
    curMode = (int) std::lround (pMode->load());
    setLatencySamples (latencyFor (curQuality));
    pendingLatency.store (-1);
    resetAll();
    directL = directR = 0.0f;
    mixSm = pMix->load() * 0.01f;
    outSm = (float) dsp::dbToGain (pOutGain->load());
    dryDelaySm = latencyFor (curQuality);
}

void PitchShifterProcessor::onHostReset() noexcept
{
    resetAll();
    directL = directR = 0.0f;
    mixSm = pMix->load() * 0.01f;
    outSm = (float) dsp::dbToGain (pOutGain->load());
    dryDelaySm = latencyFor (curQuality);
}

void PitchShifterProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;
    float* bl = buffer.getWritePointer (0);
    float* br = buffer.getWritePointer (1);

    const int mode = (int) std::lround (pMode->load());
    const int quality = (int) std::lround (pQuality->load());
    if (quality != curQuality || mode != curMode)
    {
        curQuality = quality;
        curMode = mode;
        resetAll();
    }
    const bool hq = quality == kHighQuality;
    const bool mono = isMonoOn();
    const int lat = latencyFor (quality);
    const bool preserve = pFormant->load() > 0.5f;
    const double formantSt = pFormantShift->load();
    const double anim = pAnimation->load() * 0.01;
    const float sm = 1.0f - std::exp (-1.0f / (0.005f * (float) fs));
    const double dsm = 1.0 - std::exp (-1.0 / (0.05 * fs));
    const float outT = (float) dsp::dbToGain (pOutGain->load());
    const float mixT = pMix->load() * 0.01f;

    // follow the scale: the wished intervals are moved to notes of the key
    const bool follow = pFollow->load() > 0.5f;
    if (follow && ! following)
    {
        tracker.reset();
        snapGlide = true;
    }
    following = follow;
    const int key = (int) std::lround (pKey->load());
    const int scale = (int) std::lround (pScale->load());
    int wish[1 + ids::kVoices];
    wish[0] = (int) std::lround (pSemis->load());
    for (int k = 0; k < ids::kVoices; ++k)
        wish[1 + k] = (int) std::lround (pVoice[(size_t) k][ids::vPitch]->load());
    const double glideSamples = 0.02 * fs;
    if (snapGlide || ! follow)
        for (size_t s = 0; s < glide.size(); ++s)
        {
            glide[s].snap (wish[s]);
            sounding[s].store (wish[s]);
        }
    snapGlide = false;
    int trackedNote = -2;

    // block-level targets
    const double shiftSt = pSemis->load() + pCents->load() * 0.01;
    const double shiftCents = pCents->load() * 0.01;
    float dirTL = 0, dirTR = 0;
    double dirDelayT = lat;
    if (mode == kHarmony)
    {
        if (pDirect->load() > 0.5f)
        {
            const float th = (pDirectPan->load() * 0.01f + 1.0f) * 0.7853982f;
            const float g = (float) dsp::dbToGain (pDirectLevel->load()) * 1.4142135f;
            dirTL = g * std::cos (th);
            dirTR = g * std::sin (th);
        }
        dirDelayT = lat + pDirectDelay->load() * 0.001 * fs;
    }
    const bool linked = pLink->load() > 0.5f;
    for (int k = 0; k < ids::kVoices; ++k)
    {
        auto& v = voices[(size_t) k];
        auto& p = pVoice[(size_t) k];
        const bool on = mode == kHarmony && p[ids::vOn]->load() > 0.5f;
        const float level = (float) dsp::dbToGain ((linked ? pVoice[0][ids::vLevel] : p[ids::vLevel])->load());
        const float th = (p[ids::vPan]->load() * 0.01f + 1.0f) * 0.7853982f;
        v.tL = on ? level * std::cos (th) : 0.0f;
        v.tR = on ? level * std::sin (th) : 0.0f;
        const bool shouldRun = on || std::max (v.gL, v.gR) > 1.0e-5f;
        if (shouldRun && ! v.active)
        {
            v.sh.reset();
            v.line.reset();
        }
        v.active = shouldRun;
    }

    for (int i = 0; i < n; ++i)
    {
        float l = bl[i], r = br[i];
        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        if (mono)
            l = r = 0.5f * (l + r);
        mixSm += (mixT - mixSm) * sm;
        outSm += (outT - outSm) * sm;
        dryDelaySm += (dirDelayT - dryDelaySm) * dsm;
        const double dd = std::max (1.0, dryDelaySm);
        const float dl = (float) dryLine[0].process (l, dd);
        const float dr = (float) dryLine[1].process (r, dd);

        // control points: every 32 samples of the block; on a free running count while following, so that
        // the glide does not depend on the block size
        bool control = (i & 31) == 0;
        if (follow)
        {
            const int note = tracker.push (0.5 * ((double) l + r));
            control = ctl == 0;
            ctl = (ctl + 1) & 31;
            if (note != trackedNote || control)
            {
                trackedNote = note;
                for (size_t s = 0; s < glide.size(); ++s)
                {
                    const int st = note < 0 ? wish[s] : scaleInterval (note, wish[s], key, scale);
                    glide[s].set (st, glideSamples);
                    sounding[s].store (st, std::memory_order_relaxed);
                }
            }
            for (auto& g : glide)
                g.advance();
        }

        float oL = 0.0f, oR = 0.0f;
        if (mode == kShift)
        {
            if (control)
            {
                const double st = follow ? glide[0].value + shiftCents : shiftSt;
                for (int c = 0; c < 2; ++c)
                    shift[(size_t) c].pv.setParams (std::pow (2.0, st / 12.0), preserve, formantSt),
                        shift[(size_t) c].gran.setSemitones (st);
            }
            const float wl = shift[0].run (l, hq);
            const float wr = mono ? wl : shift[1].run (r, hq);
            oL = dl + (wl - dl) * mixSm;
            oR = dr + (wr - dr) * mixSm;
        }
        else
        {
            directL += (dirTL - directL) * sm;
            directR += (dirTR - directR) * sm;
            oL = dl * directL;
            oR = dr * directR;
            const float m = 0.5f * (l + r);
            for (int k = 0; k < ids::kVoices; ++k)
            {
                auto& v = voices[(size_t) k];
                if (! v.active)
                    continue;
                auto& p = pVoice[(size_t) k];
                if (control)
                {
                    if (--v.countdown < 0)
                    {
                        v.t1 = nextRandom (v.rng);
                        v.t2 = nextRandom (v.rng);
                        v.countdown = (int) (fs * (0.25 + 0.2 * (nextRandom (v.rng) + 1.0)) / 32.0);
                    }
                    const float as = 1.0f - std::exp (-32.0f / (0.15f * (float) fs));
                    v.a1 += (v.t1 - v.a1) * as;
                    v.a2 += (v.t2 - v.a2) * as;
                    const double pitch = follow ? glide[(size_t) k + 1].value : (double) p[ids::vPitch]->load();
                    const double st = pitch + p[ids::vCents]->load() * 0.01 + anim * 0.18 * v.a1;
                    v.sh.pv.setParams (std::pow (2.0, st / 12.0), preserve, formantSt + p[ids::vFormant]->load());
                    v.sh.gran.setSemitones (st);
                }
                const double dly = std::max (1.0, p[ids::vDelay]->load() * 0.001 * fs + anim * 0.006 * fs * (1.0 + v.a2));
                v.delaySm += (dly - v.delaySm) * dsm;
                const float w = (float) v.line.process (v.sh.run (m, hq), v.delaySm);
                v.gL += (v.tL - v.gL) * sm;
                v.gR += (v.tR - v.gR) * sm;
                oL += w * v.gL;
                oR += w * v.gR;
            }
            if (mono)
                oL = oR = 0.5f * (oL + oR);
        }
        oL *= outSm;
        oR *= outSm;
        bl[i] = std::clamp (std::isfinite (oL) ? oL : 0.0f, -8.0f, 8.0f);
        br[i] = std::clamp (std::isfinite (oR) ? oR : 0.0f, -8.0f, 8.0f);
    }
    float pk[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
        pk[0] = std::max (pk[0], std::abs (bl[i])), pk[1] = std::max (pk[1], std::abs (br[i]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (pk[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (pk[1]));
}
} // namespace ofx::pitchshifter
