#include "Engine.h"

namespace ofx::synth
{
namespace
{
    constexpr double kVoiceGain = 0.14;
    constexpr double kFadeSeconds = 0.003;

    double noteHz (double note) noexcept { return 440.0 * std::exp2 ((note - 69.0) / 12.0); }
    double clamp01 (double x) noexcept { return std::clamp (x, 0.0, 1.0); }
}

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    Tables::get();
    for (auto& v : voices)
    {
        v.string.prepare (fs);
        for (auto& f : v.filter)
            f.prepare (fs);
    }
    inputFilter.prepare (fs);
    fx.prepare (fs);
    reset();
}

void Engine::reset() noexcept
{
    std::uint32_t s = 0x9e3779b9u;
    for (auto& v : voices)
    {
        for (auto& e : v.env)
            e.reset();
        v.keyDown = v.sustained = v.pendingValid = v.stereo = false;
        v.fadeLeft = 0;
        for (auto& o : v.osc)
        {
            for (int u = 0; u < kMaxUnison; ++u)
            {
                o.phase[u] = (double) xorshift (s) / 4294967296.0;
                for (double& x : o.extra[u])
                    x = (double) xorshift (s) / 4294967296.0;
            }
            o.seed = xorshift (s) | 1u;
        }
        v.noiseSeed = xorshift (s) | 1u;
        v.string.reset();
        for (auto& f : v.filter)
            f.reset();
    }
    arp.reset();
    fx.reset();
    inputFilter.reset();
    bend.fill (0.0);
    pressure.fill (0.0);
    wheel.fill (0.0);
    pedal.fill (false);
    for (auto& channel : polyPressure)
        channel.fill (0.0f);
    numKeys = 0;
    ages = counter = 0;
    lastPitch = -1.0;
    seed = 0x1234567u;
    for (int i = 0; i < kLfoCount; ++i)
        globalLfo[i].start (0x51ed27u * (std::uint32_t) (i + 1));
    std::fill (std::begin (lastSource), std::end (lastSource), 0.0);
    fxMod = {};
    sleeping = true;
    killing = false;
    killGain = 1.0;
    quiet = 0;
    firstBlock = true;
    lastMode = -1;
    needsControl = false;
    for (auto& n : shown)
        n.store (0, std::memory_order_relaxed);
}

int Engine::activeVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        n += v.active() ? 1 : 0;
    return n;
}

bool Engine::keysHeld() const noexcept
{
    for (const auto& v : voices)
        if (v.active() && v.keyDown)
            return true;
    return false;
}

// ------------------------------------------------------------------------------------------ MIDI
void Engine::handle (const MidiEvent& e) noexcept
{
    const int type = e.status & 0xf0, channel = e.status & 0x0f, d1 = e.data1 & 127, d2 = e.data2 & 127;
    if (type < 0x80 || type > 0xe0)
        return;
    const int wanted = choice (pChannel);
    if (wanted != 0 && channel != wanted - 1)
        return;
    switch (type)
    {
        case 0x90:
            if (d2 > 0)
            {
                if (flag (pArpOn))
                    arp.noteOn (channel, d1, (float) d2 / 127.0f);
                else
                    play (channel, d1, (float) d2 / 127.0f);
                break;
            }
            [[fallthrough]];
        case 0x80:
            // both, so that a note held while the arpeggiator was switched cannot stay
            arp.noteOff (channel, d1);
            if (! flag (pArpOn))
                release (channel, d1);
            break;
        case 0xa0: polyPressure[(size_t) channel][(size_t) d1] = (float) d2 / 127.0f; break;
        case 0xb0:
            if (d1 == 1)
                wheel[(size_t) channel] = d2 / 127.0;
            else if (d1 == 64)
            {
                pedal[(size_t) channel] = d2 >= 64;
                if (d2 < 64)
                    pedalUp (channel);
            }
            else if (d1 == 120)
                soundOff();
            else if (d1 == 121)
            {
                wheel[(size_t) channel] = bend[(size_t) channel] = pressure[(size_t) channel] = 0.0;
                polyPressure[(size_t) channel].fill (0.0f);
                pedal[(size_t) channel] = false;
                pedalUp (channel);
            }
            else if (d1 == 123)
                releaseAll();
            break;
        case 0xd0: pressure[(size_t) channel] = d1 / 127.0; break;
        case 0xe0: bend[(size_t) channel] = std::clamp (((d2 << 7 | d1) - 8192) / 8191.0, -1.0, 1.0); break;
        default: break;
    }
}

void Engine::play (int channel, int note, float velocity) noexcept
{
    if (sleeping || activeVoices() == 0)
        for (int i = 0; i < kLfoCount; ++i)
            if (! flag (lfo (i, lPerVoice)) && ! keysHeld())
                globalLfo[i].start (0x51ed27u * (std::uint32_t) (i + 1));
    needsControl = needsControl || sleeping;
    sleeping = false;
    killing = false;
    killGain = 1.0;
    quiet = 0;

    if (choice (pMode) != vmPoly)
    {
        for (int i = 0; i < numKeys; ++i)
            if (keys[i].channel == channel && keys[i].note == note)
            {
                std::copy (keys + i + 1, keys + numKeys, keys + i);
                --numKeys;
                break;
            }
        if (numKeys == kMaxKeys)
        {
            std::copy (keys + 1, keys + numKeys, keys);
            --numKeys;
        }
        keys[numKeys++] = { channel, note, velocity, true };
        playMono (true);
        return;
    }

    NoteStart start { channel, note, velocity, (double) note, 0.0, false };
    const double glide = 0.001 * p[pGlide] * fs;
    if (glide >= 1.0 && lastPitch >= 0.0 && (choice (pGlideMode) == 0 || keysHeld()))
    {
        start.from = lastPitch;
        start.glideSamples = glide;
    }
    lastPitch = note;

    const int limit = std::clamp (choice (pVoices), 1, kMaxVoices), priority = choice (pPriority);
    Voice* found = nullptr;
    for (int i = 0; i < limit && found == nullptr; ++i) // the same key again keeps its voice
        if (voices[(size_t) i].active() && voices[(size_t) i].channel == channel && voices[(size_t) i].note == note)
            found = &voices[(size_t) i];
    if (found != nullptr && ! found->pendingValid)
    {
        startVoice (*found, start);
        return;
    }
    if (found == nullptr)
        for (int i = 0; i < limit && found == nullptr; ++i)
            if (! voices[(size_t) i].active())
                found = &voices[(size_t) i];
    if (found != nullptr && ! found->active())
    {
        startVoice (*found, start);
        return;
    }
    if (found == nullptr) // let go voices first, the oldest one
        for (int i = 0; i < limit; ++i)
        {
            auto& v = voices[(size_t) i];
            if (v.releasing() && (found == nullptr || v.age < found->age))
                found = &v;
        }
    if (found == nullptr)
    {
        for (int i = 0; i < limit; ++i)
        {
            auto& v = voices[(size_t) i];
            if (found == nullptr || (priority == prLast && v.age < found->age) || (priority == prLow && v.note > found->note)
                || (priority == prHigh && v.note < found->note))
                found = &v;
        }
        if ((priority == prLow && note > found->note) || (priority == prHigh && note < found->note))
            return;
    }
    stealVoice (*found, start);
}

void Engine::playMono (bool newKey) noexcept
{
    auto& v = voices[0];
    if (numKeys == 0)
    {
        if (v.active() && ! v.releasing())
        {
            v.keyDown = v.sustained = false;
            gateOff (v);
        }
        return;
    }
    const int priority = choice (pPriority);
    int best = numKeys - 1;
    for (int i = numKeys - 2; i >= 0; --i)
        if ((priority == prLow && keys[i].note < keys[best].note) || (priority == prHigh && keys[i].note > keys[best].note))
            best = i;
    const Key& k = keys[best];

    const bool sounding = v.active() && ! v.releasing();
    if (sounding && v.channel == k.channel && v.note == k.note && ! (newKey && best == numKeys - 1))
    {
        v.keyDown = k.down;
        v.sustained = ! k.down;
        return;
    }
    NoteStart start { k.channel, k.note, k.velocity, (double) k.note, 0.0, false };
    const double glide = 0.001 * p[pGlide] * fs;
    if (glide >= 1.0 && lastPitch >= 0.0 && (choice (pGlideMode) == 0 || sounding))
    {
        start.from = v.active() ? v.pitch : lastPitch;
        start.glideSamples = glide;
    }
    lastPitch = k.note;

    if (sounding && choice (pMode) == vmLegato)
    {
        // the envelopes go on, only the pitch moves
        v.channel = k.channel;
        v.note = k.note;
        v.keyDown = k.down;
        v.sustained = ! k.down;
        v.target = k.note;
        if (start.glideSamples > 0.0)
            v.glideStep = std::abs (v.target - v.pitch) / start.glideSamples;
        else
            v.pitch = v.target;
        if (v.pendingValid)
            v.pending = start;
        return;
    }
    if (v.pendingValid)
    {
        v.pending = start;
        v.channel = k.channel;
        v.note = k.note;
        return;
    }
    startVoice (v, start);
}

void Engine::release (int channel, int note) noexcept
{
    if (choice (pMode) != vmPoly)
    {
        for (int i = 0; i < numKeys; ++i)
            if (keys[i].channel == channel && keys[i].note == note && keys[i].down)
            {
                keys[i].down = false;
                if (! pedal[(size_t) channel])
                {
                    std::copy (keys + i + 1, keys + numKeys, keys + i);
                    --numKeys;
                }
                playMono (false);
                break;
            }
        return;
    }
    for (auto& v : voices)
        if (v.active() && v.keyDown && v.channel == channel && v.note == note)
            endKey (v);
}

void Engine::endKey (Voice& v) noexcept
{
    v.keyDown = false;
    if (v.pendingValid)
        v.pending.released = true;
    if (pedal[(size_t) v.channel])
        v.sustained = true;
    else if (! v.pendingValid)
        gateOff (v);
}

void Engine::pedalUp (int channel) noexcept
{
    for (int i = numKeys - 1; i >= 0; --i)
        if (keys[i].channel == channel && ! keys[i].down)
        {
            std::copy (keys + i + 1, keys + numKeys, keys + i);
            --numKeys;
        }
    for (auto& v : voices)
        if (v.sustained && v.channel == channel)
        {
            v.sustained = false;
            if (! v.keyDown && ! v.pendingValid)
                gateOff (v);
        }
    if (choice (pMode) != vmPoly)
        playMono (false);
}

void Engine::releaseAll() noexcept
{
    numKeys = 0;
    arp.clear (*this);
    for (auto& v : voices)
        if (v.active() && v.keyDown)
            endKey (v);
}

void Engine::soundOff() noexcept
{
    numKeys = 0;
    arp.clear (*this);
    for (auto& v : voices)
    {
        v.keyDown = v.sustained = false;
        if (! v.active())
            continue;
        v.pendingValid = false;
        if (v.fadeLeft == 0)
            v.fadeLeft = (int) (kFadeSeconds * fs);
    }
    killing = true;
}

void Engine::gateOff (Voice& v) noexcept
{
    for (auto& e : v.env)
        e.gateOff();
}

void Engine::gateOn (Voice& v) noexcept
{
    for (int i = 0; i < kEnvCount; ++i)
        v.env[i].gateOn (envShape[i]);
}

void Engine::stealVoice (Voice& v, const NoteStart& start) noexcept
{
    v.pending = start;
    v.pendingValid = true;
    v.channel = start.channel;
    v.note = start.note;
    v.keyDown = true;
    v.sustained = false;
    v.age = ++ages;
    if (v.fadeLeft == 0)
        v.fadeLeft = std::max (1, (int) (kFadeSeconds * fs));
}

void Engine::startVoice (Voice& v, const NoteStart& start) noexcept
{
    const bool fresh = ! v.env[0].active();
    v.pendingValid = false;
    v.fadeLeft = 0;
    v.channel = start.channel;
    v.note = start.note;
    v.velocity = start.velocity;
    const int curve = choice (pVelCurve);
    v.velocityShaped = curve == 1 ? std::sqrt (start.velocity) : curve == 2 ? start.velocity * start.velocity : start.velocity;
    v.keyDown = true;
    v.sustained = false;
    v.age = ++ages;
    v.target = start.note;
    v.pitch = start.glideSamples > 0.0 ? start.from : (double) start.note;
    v.glideStep = start.glideSamples > 0.0 ? std::abs (v.target - v.pitch) / start.glideSamples : 0.0;
    v.randomValue = randomBipolar (seed);
    for (int i = 0; i < kLfoCount; ++i)
        v.lfo[i].start (xorshift (seed));

    if (fresh)
    {
        v.stereo = v.over = false;
        for (auto& e : v.env)
            e.reset();
        for (auto& d : v.down)
            d[0].reset(), d[1].reset();
        v.downRing.reset();
        std::memset (v.soften, 0, sizeof (v.soften));
        for (int i = 0; i < kOscCount; ++i)
        {
            auto& o = v.osc[i];
            std::memset (o.ring, 0, sizeof (o.ring));
            std::memset (o.band, 0, sizeof (o.band));
            o.at = 0;
            if (flag (osc (i, oRetrig)))
                for (int u = 0; u < kMaxUnison; ++u)
                {
                    // The copies start apart, or they would begin as one loud comb. A copy and its mirror in the
                    // detune get opposite phases, so the two channels carry the same interference.
                    const int count = std::clamp (choice (pUnison), 1, kMaxUnison);
                    const int pair = std::max (0, std::min (u, count - 1 - u));
                    const double apart = 2 * u == count - 1 ? 0.0 : (u < count - 1 - u ? 1.0 : -1.0) * (0.309 + 0.618034 * pair);
                    const double phase = p[osc (i, oPhase)] / 360.0 + apart;
                    o.phase[u] = o.master[u] = phase - std::floor (phase);
                    o.mod[u] = 0.0;
                    for (int k = 0; k < 6; ++k)
                    {
                        const double x = 0.13 * (k + 1) + 0.27 * pair + p[osc (i, oPhase)] / 360.0;
                        o.extra[u][k] = x - std::floor (x);
                    }
                }
        }
        if (flag (osc (0, oRetrig)))
            v.subOsc.phase[0] = 0.0;
        std::memset (v.noiseState, 0, sizeof (v.noiseState));
        v.string.reset();
        for (auto& f : v.filter)
            f.reset();
    }
    gateOn (v);
    control (v, fresh);
    if (flag (pStringOn))
        v.string.pluck (p[pStringPos], p[pStringBright], v.noiseSeed);
    if (start.released)
    {
        v.keyDown = false;
        if (pedal[(size_t) v.channel])
            v.sustained = true;
        else
            gateOff (v);
    }
}

// ------------------------------------------------------------------------------------------ modulation
void Engine::modulate (const double* source, double* dest) const noexcept
{
    std::fill (dest, dest + kNumDests, 0.0);
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const int from = choice (matrix (i, mSource)), to = choice (matrix (i, mDest));
        if (from <= sNone || to <= dNone || from >= kNumSources || to >= kNumDests)
            continue;
        const double amount = p[matrix (i, mAmount)];
        double value = source[from];
        if (const int via = choice (matrix (i, mVia)); via > sNone && via < kNumSources)
        {
            const bool bipolar = via <= sLfo4 || via == sKey || via == sRandom;
            value *= bipolar ? 0.5 + 0.5 * source[via] : std::abs (source[via]);
        }
        // pitch: squared, so that small amounts are fine enough for a vibrato; +-48 semitones
        const bool pitch = to >= dPitch && to <= dPitch3;
        dest[to] += value * (pitch ? 48.0 * amount * std::abs (amount) : amount);
    }
}

double Engine::lfoRate (int i, double mod) const noexcept
{
    double hz = p[lfo (i, lRate)];
    if (flag (lfo (i, lSync)))
        hz = dsp::beatsToHz (tempo.bpm, dsp::syncedBeats (choice (lfo (i, lDiv)), choice (lfo (i, lMod))));
    if (mod != 0.0)
        hz *= std::exp2 (4.0 * std::clamp (mod, -2.0, 2.0));
    return std::min (hz, 200.0) / fs;
}

void Engine::globalControl() noexcept
{
    // what the effects and the free running LFOs see: the newest voice
    for (int i = 0; i < kLfoCount; ++i)
        if (! flag (lfo (i, lPerVoice)))
        {
            const double fade = p[lfo (i, lFade)] * 0.001 * fs;
            const auto wave = static_cast<LfoWave> (choice (lfo (i, lWave)));
            lastSource[sLfo1 + i] = globalLfo[i].value (wave) * (fade > 0.0 ? std::min (1.0, globalLfo[i].age / fade) : 1.0);
        }
    for (int c = 0; c < kMacroCount; ++c)
        lastSource[sMacro1 + c] = p[pMacro + c];

    double dest[kNumDests];
    modulate (lastSource, dest);
    for (int i = 0; i < kLfoCount; ++i)
        globalRate[i] = lfoRate (i, dest[dLfoRate1 + i]);
    fxMod = { dest[dDriveFx], dest[dChorusDepth], dest[dPhaserDepth], dest[dDelayMix],
              dest[dDelayFeedback], dest[dReverbMix], dest[dRotaryMix] };

    if (tempo.playing && tempo.hasPpq)
        for (int i = 0; i < kLfoCount; ++i)
            if (! flag (lfo (i, lPerVoice)) && flag (lfo (i, lSync)) && ! flag (lfo (i, lOneShot)))
            {
                const double beats = dsp::syncedBeats (choice (lfo (i, lDiv)), choice (lfo (i, lMod)));
                const double cycles = (blockPpq + blockPos * tempo.bpm / (60.0 * fs)) / beats;
                const double phase = cycles - std::floor (cycles);
                if (phase < globalLfo[i].phase - 0.5)
                {
                    globalLfo[i].previous = globalLfo[i].target;
                    globalLfo[i].target = randomBipolar (globalLfo[i].seed);
                }
                globalLfo[i].phase = phase;
            }

    fx.set (p, fxMod, tempo.bpm);
    if (flag (pInputFilter))
        inputFilter.set (choice (filter (0, fType)), p[filter (0, fCutoff)], p[filter (0, fReso)], p[filter (0, fDrive)]);
}

void Engine::control (Voice& v, bool snap) noexcept
{
    double source[kNumSources] = {};
    for (int i = 0; i < kLfoCount; ++i)
    {
        if (flag (lfo (i, lPerVoice)))
        {
            const double fade = p[lfo (i, lFade)] * 0.001 * fs;
            source[sLfo1 + i] = v.lfo[i].value (static_cast<LfoWave> (choice (lfo (i, lWave))))
                                * (fade > 0.0 ? std::min (1.0, v.lfo[i].age / fade) : 1.0);
        }
        else
            source[sLfo1 + i] = lastSource[sLfo1 + i];
    }
    const size_t ch = (size_t) v.channel;
    for (int i = 0; i < kEnvCount; ++i)
        source[sEnv1 + i] = v.env[i].get();
    source[sVelocity] = v.velocityShaped;
    source[sKey] = (v.note - 60) / 60.0;
    source[sWheel] = wheel[ch];
    source[sAftertouch] = std::max (pressure[ch], (double) polyPressure[ch][(size_t) v.note]);
    source[sBend] = bend[ch];
    source[sRandom] = v.randomValue;
    for (int c = 0; c < kMacroCount; ++c)
        source[sMacro1 + c] = p[pMacro + c];

    double mod[kNumDests];
    modulate (source, mod);
    for (int i = 0; i < kLfoCount; ++i)
        v.lfoRate[i] = lfoRate (i, mod[dLfoRate1 + i]);
    if (v.age == ages) // the newest voice speaks for the effects
        std::copy (source, source + kNumSources, lastSource);

    const int ramp = snap ? 0 : kControl;
    const double base = v.pitch + bend[ch] * p[pBendRange] + 0.01 * p[pTune] + mod[dPitch];

    // unison
    const int unison = std::clamp (choice (pUnison), 1, kMaxUnison);
    const double detune = clamp01 (p[pDetune] + mod[dDetune]), spread = p[pUniWidth], norm = 1.0 / std::sqrt ((double) unison);
    double ratio[kMaxUnison];
    float left[kMaxUnison], right[kMaxUnison];
    for (int u = 0; u < unison; ++u)
    {
        const double off = unison > 1 ? 2.0 * u / (unison - 1) - 1.0 : 0.0;
        ratio[u] = std::exp2 (off * detune * 50.0 / 1200.0);
        // a copy and its mirror in the detune go to opposite sides, so the two channels stay equally loud
        const double side = off * spread * ((std::min (u, unison - 1 - u) & 1) != 0 ? -1.0 : 1.0);
        left[u] = (float) (norm * std::min (1.0, 1.0 - side));
        right[u] = (float) (norm * std::min (1.0, 1.0 + side));
    }

    bool stereo = unison > 1 && spread > 0.0;
    const auto gains = [&] (int s, double level, double pan)
    {
        v.gainL[s].to ((float) (level * std::min (1.0, 1.0 - pan)), ramp);
        v.gainR[s].to ((float) (level * std::min (1.0, 1.0 + pan)), ramp);
        v.sourceOn[s] = ! (v.gainL[s].silent() && v.gainR[s].silent());
        stereo = stereo || (pan != 0.0 && level > 0.0);
    };

    for (int i = 0; i < kOscCount; ++i)
    {
        auto& s = v.setup[i];
        s.wave = choice (osc (i, oWave));
        s.unison = unison;
        s.shape = clamp01 (p[osc (i, oShape)] + mod[dShape1 + i]);
        const double note = (flag (osc (i, oKeytrack)) ? base : 60.0 + mod[dPitch]) + 12.0 * p[osc (i, oOctave)]
                            + p[osc (i, oSemi)] + 0.01 * p[osc (i, oFine)] + mod[dPitch1 + i];
        const double dt = noteHz (std::clamp (note, -24.0, 136.0)) / fs;
        for (int u = 0; u < unison; ++u)
        {
            s.dt[u] = std::min (0.45, dt * ratio[u]);
            s.left[u] = left[u];
            s.right[u] = right[u];
        }
        gains (i, flag (osc (i, oOn)) ? clamp01 (p[osc (i, oLevel)] + mod[dLevel1 + i]) : 0.0,
               std::clamp (p[osc (i, oPan)] + mod[dPan1 + i], -1.0, 1.0));
    }

    {
        auto& s = v.subSetup;
        const int wave = choice (pSubWave);
        s.wave = wave == 0 ? wSine : wave == 1 ? wTriangle : wPulse;
        s.shape = 0.0;
        s.unison = 1;
        s.dt[0] = std::min (0.45, noteHz (base - (choice (pSubOctave) == 0 ? 12.0 : 24.0)) / fs);
        s.left[0] = s.right[0] = 1.0f;
        gains (3, flag (pSubOn) ? clamp01 (p[pSubLevel] + mod[dSubLevel]) : 0.0, 0.0);
    }
    gains (4, flag (pNoiseOn) ? clamp01 (p[pNoiseLevel] + mod[dNoiseLevel]) : 0.0, 0.0);
    gains (5, flag (pStringOn) ? clamp01 (p[pStringLevel] + mod[dStringLevel]) : 0.0, 0.0);
    if (flag (pStringOn))
        v.string.set (noteHz (base + 12.0 * p[pStringOctave]), p[pStringDecay], p[pStringBright]);
    v.ringGain.to ((float) clamp01 (p[pRing] + mod[dRing]), ramp);
    const double fm2 = clamp01 (p[pFm21] + mod[dFm21]), fm3 = clamp01 (p[pFm31] + mod[dFm31]);
    // used to mix the two modulators, see renderCore. A modulator with sharp edges throws side bands far beyond any
    // oversampling on high notes: there its depth is held down.
    const auto held = [&] (int modulator, double depth)
    {
        const int wave = v.setup[modulator].wave;
        const double dt = v.setup[modulator].dt[0];
        return wave == wSine || wave == wTriangle ? depth : std::min (depth, std::max (0.07, 5.0e-5 / (dt * dt)));
    };
    v.setup[0].fmDepth = held (1, fm2 * fm2);
    v.setup[1].fmDepth = held (2, fm3 * fm3);
    // FM, ring and a synced smooth wave make partials far above the output rate
    const int master = choice (osc (0, oWave));
    v.over = v.over || fm2 > 0.0 || fm3 > 0.0 || ! v.ringGain.silent() || (flag (pSync) && master != wSaw && master != wPulse);

    for (int s = 0; s < 3; ++s)
        v.route[s] = choice (osc (s, oRoute));
    v.route[3] = choice (pSubRoute);
    v.route[4] = choice (pNoiseRoute);
    v.route[5] = choice (pStringRoute);

    for (int i = 0; i < kFilterCount; ++i)
    {
        if (! flag (filter (i, fOn)))
            continue;
        const int offset = i * (dCutoff2 - dCutoff1);
        const double octaves = 8.0 * (p[filter (i, fEnv)] * v.env[1].get() + mod[dCutoff1 + offset])
                               + p[filter (i, fKey)] * (base - 60.0) / 12.0;
        v.filter[i].set (choice (filter (i, fType)), p[filter (i, fCutoff)] * std::exp2 (std::clamp (octaves, -12.0, 12.0)),
                         clamp01 (p[filter (i, fReso)] + mod[dReso1 + offset]), clamp01 (p[filter (i, fDrive)] + mod[dDrive1 + offset]));
    }

    const double sensitivity = p[pVelAmount];
    const double amp = kVoiceGain * (1.0 - sensitivity + sensitivity * v.velocityShaped) * std::clamp (1.0 + mod[dAmp], 0.0, 2.0);
    const double pan = std::clamp (mod[dPan], -1.0, 1.0);
    v.amp.to ((float) amp, ramp);
    v.panL.to ((float) std::min (1.0, 1.0 - pan), ramp);
    v.panR.to ((float) std::min (1.0, 1.0 + pan), ramp);
    stereo = stereo || pan != 0.0;
    if (stereo && ! v.stereo)
    {
        for (auto& f : v.filter)
            f.copyLeftToRight();
        for (auto& d : v.down)
            d[1] = d[0];
        v.stereo = true;
    }
}

// ------------------------------------------------------------------------------------------ rendering
void Engine::renderCore (Voice& v, double* outL, double* outR, int n, int fadeFrom) noexcept
{
    float bus[3][2][kControl]; // filter 1, filter 2, direct
    std::memset (bus, 0, sizeof (bus));
    const bool stereo = v.stereo;
    const int routing = choice (pRouting);

    const auto send = [&] (int source, const float* l, const float* r)
    {
        const int to = routing == rPerSource ? v.route[source] : toFilter1;
        auto gl = v.gainL[source], gr = v.gainR[source];
        for (int i = 0; i < n; ++i)
        {
            const float a = gl.next() * l[i], b = stereo ? gr.next() * r[i] : 0.0f;
            if (to == toFilter1 || to == toBoth)
            {
                bus[0][0][i] += a;
                bus[0][1][i] += b;
            }
            if (to == toFilter2 || to == toBoth)
            {
                bus[1][0][i] += a;
                bus[1][1][i] += b;
            }
            if (to == toOutput)
            {
                bus[2][0][i] += a;
                bus[2][1][i] += b;
            }
        }
    };

    // ---- oscillators: the modulators first
    const int over = v.over ? kOver : 1, m = n * over;
    float first[3][kControl * kOver], fm[kControl * kOver];
    const double fm2 = v.setup[0].fmDepth, fm3 = v.setup[1].fmDepth;
    const bool ring = ! v.ringGain.silent(), sync = flag (pSync);
    for (int i : { 1, 2, 0 })
    {
        auto setup = v.setup[i];
        setup.fm = nullptr;
        setup.fmDepth = 0.0;
        const bool needed = v.sourceOn[i] || (i == 1 && (fm2 > 0.0 || ring)) || (i == 2 && fm3 > 0.0) || (i == 0 && ring);
        if (! needed)
        {
            std::fill (first[i], first[i] + m, 0.0f);
            if (i == 1 && sync) // the master runs even when silent
                for (int u = 0; u < setup.unison; ++u)
                    v.osc[1].phase[u] = std::fmod (v.osc[1].phase[u] + setup.dt[u] * n, 1.0);
            continue;
        }
        if (i == 0)
        {
            if (fm2 > 0.0 || fm3 > 0.0)
            {
                // a modulator with sharp edges or many harmonics is softened above its 4th harmonic, or its side bands
                // would reach far beyond any oversampling
                std::fill (fm, fm + m, 0.0f);
                for (int mo = 0; mo < 2; ++mo)
                {
                    const double depth = mo == 0 ? fm2 : fm3;
                    if (depth <= 0.0)
                        continue;
                    const auto& source = v.setup[mo + 1];
                    const bool smooth = source.wave == wSine || source.wave == wTriangle;
                    const double a = smooth ? 1.0 : 1.0 - std::exp (-kTwoPi * std::min (0.45, 4.0 * source.dt[0]) / over);
                    double* z = v.soften[mo];
                    for (int k = 0; k < m; ++k)
                    {
                        z[0] += a * (first[mo + 1][k] - z[0]);
                        z[1] += a * (z[0] - z[1]);
                        fm[k] += (float) (depth * z[1]);
                    }
                }
                setup.fm = fm;
                setup.fmDepth = 0.8;
            }
            setup.sync = sync;
            for (int u = 0; u < setup.unison; ++u)
                setup.masterDt[u] = v.setup[1].dt[u];
        }
        setup.over = over;
        float l[kControl * kOver] = {}, r[kControl * kOver] = {};
        renderOscillator (v.osc[i], setup, l, stereo ? r : nullptr, first[i], m);
        if (v.over)
        {
            v.down[i][0].process (l, l, n);
            if (stereo)
                v.down[i][1].process (r, r, n);
        }
        if (v.sourceOn[i])
            send (i, l, r);
    }
    if (ring)
    {
        auto gain = v.ringGain;
        const int to = routing == rPerSource ? v.route[0] : toFilter1;
        float product[kControl * kOver];
        for (int i = 0; i < m; ++i)
            product[i] = first[0][i] * first[1][i];
        if (v.over)
            v.downRing.process (product, product, n);
        for (int i = 0; i < n; ++i)
        {
            const float y = gain.next() * 1.6f * product[i];
            for (int b = 0; b < 3; ++b)
                if (to == b || (to == toBoth && b < 2))
                {
                    bus[b][0][i] += y;
                    if (stereo)
                        bus[b][1][i] += y;
                }
        }
    }

    // ---- sub, noise, string
    if (v.sourceOn[3])
    {
        float y[kControl] = {};
        renderOscillator (v.subOsc, v.subSetup, y, nullptr, nullptr, n);
        send (3, y, y);
    }
    if (v.sourceOn[4])
    {
        float y[kControl];
        const int type = choice (pNoiseType);
        const double colour = p[pNoiseColour];
        const double k = 1.0 - std::exp (-kTwoPi * std::min (0.45 * fs, 100.0 * std::pow (150.0, colour < 0.5 ? 2.0 * colour : 2.0 * colour - 1.0)) / fs);
        double* z = v.noiseState;
        for (int i = 0; i < n; ++i)
        {
            const double white = randomBipolar (v.noiseSeed);
            double x = 0.87 * white;
            if (type == 1) // three slow poles add up to about -3 dB per octave
            {
                z[0] = 0.99765 * z[0] + white * 0.0990460;
                z[1] = 0.96300 * z[1] + white * 0.2965164;
                z[2] = 0.57000 * z[2] + white * 1.0526913;
                x = 0.33 * (z[0] + z[1] + z[2] + white * 0.1848);
            }
            else if (type == 2) // below the middle a low pass, above it a high pass
            {
                z[3] += k * (white - z[3]);
                x = colour < 0.5 ? z[3] * std::sqrt ((2.0 - k) / k) * 0.87 : (white - z[3]) * 0.87;
            }
            y[i] = (float) x;
        }
        send (4, y, y);
    }
    if (v.sourceOn[5])
    {
        float y[kControl];
        v.string.process (y, n);
        send (5, y, y);
    }

    // ---- filters
    const bool on1 = flag (filter (0, fOn)), on2 = flag (filter (1, fOn));
    float out[2][kControl];
    for (int c = 0; c < (stereo ? 2 : 1); ++c)
    {
        float* a = bus[0][c];
        float* b = bus[1][c];
        if (routing == rSerial)
        {
            if (on1)
                v.filter[0].process (c, a, n);
            if (on2)
                v.filter[1].process (c, a, n);
            std::copy (a, a + n, out[c]);
        }
        else if (routing == rParallel)
        {
            std::copy (a, a + n, b);
            if (on1)
                v.filter[0].process (c, a, n);
            if (on2)
                v.filter[1].process (c, b, n);
            if (on1 && on2)
                for (int i = 0; i < n; ++i)
                    out[c][i] = a[i] + b[i];
            else
                std::copy (on2 ? b : a, (on2 ? b : a) + n, out[c]);
        }
        else
        {
            if (on1)
                v.filter[0].process (c, a, n);
            if (on2)
                v.filter[1].process (c, b, n);
            for (int i = 0; i < n; ++i)
                out[c][i] = a[i] + b[i] + bus[2][c][i];
        }
    }

    // ---- amplifier
    const float* right = stereo ? out[1] : out[0];
    const double fadeStep = 1.0 / std::max (1.0, std::floor (kFadeSeconds * fs));
    for (int i = 0; i < n; ++i)
    {
        double gain = v.env[0].next (envShape[0]) * v.amp.next();
        if (fadeFrom > 0)
            gain *= std::max (0, fadeFrom - i - 1) * fadeStep;
        outL[i] += gain * v.panL.next() * out[0][i];
        outR[i] += gain * v.panR.next() * right[i];
    }

    // the ramps used by send() were copies
    for (int s = 0; s < kSources; ++s)
        for (int i = 0; i < n; ++i)
        {
            v.gainL[s].next();
            v.gainR[s].next();
        }
    for (int i = 0; i < n; ++i)
        v.ringGain.next();
}

void Engine::renderVoice (Voice& v, double* l, double* r, int n) noexcept
{
    const auto step = [&] (int count)
    {
        for (int i = 0; i < count; ++i)
        {
            v.env[1].next (envShape[1]);
            v.env[2].next (envShape[2]);
        }
        for (int i = 0; i < kLfoCount; ++i)
            v.lfo[i].advance (v.lfoRate[i] * count, count, flag (lfo (i, lOneShot)));
        if (v.glideStep > 0.0)
        {
            const double move = v.glideStep * count;
            v.pitch = std::abs (v.target - v.pitch) <= move ? v.target : v.pitch + (v.target > v.pitch ? move : -move);
        }
    };

    int done = 0;
    if (v.fadeLeft > 0)
    {
        const int m = std::min (n, v.fadeLeft);
        renderCore (v, l, r, m, v.fadeLeft);
        step (m);
        v.fadeLeft -= m;
        done = m;
        if (v.fadeLeft == 0)
        {
            for (auto& e : v.env)
                e.reset();
            if (v.pendingValid)
            {
                const auto start = v.pending;
                startVoice (v, start);
            }
        }
    }
    if (done < n && v.env[0].active() && v.fadeLeft == 0)
    {
        renderCore (v, l + done, r + done, n - done, 0);
        step (n - done);
    }
}

void Engine::apply() noexcept
{
    for (int i = 0; i < kEnvCount; ++i)
        envShape[i].set (fs, p[env (i, eDelay)], p[env (i, eAttack)], p[env (i, eHold)], p[env (i, eDecay)],
                         p[env (i, eSustain)], p[env (i, eRelease)], p[env (i, eCurve)]);

    // switches that would leave notes behind
    const int mode = choice (pMode);
    if (mode != lastMode && lastMode >= 0)
    {
        releaseAll();
        for (auto& v : voices)
            if (v.sustained)
            {
                v.sustained = false;
                gateOff (v);
            }
    }
    lastMode = mode;

    const bool arpOnNow = flag (pArpOn);
    if (arpOnNow != arpRunning)
    {
        if (arpOnNow)
            releaseAll();
        else
            arp.clear (*this);
        arpRunning = arpOnNow;
    }
    const int limit = mode == vmPoly ? std::clamp (choice (pVoices), 1, kMaxVoices) : 1;
    for (int i = limit; i < kMaxVoices; ++i)
        if (voices[(size_t) i].active() && ! voices[(size_t) i].releasing())
        {
            auto& v = voices[(size_t) i];
            v.keyDown = v.sustained = v.pendingValid = false;
            gateOff (v);
        }

    Arpeggiator::Settings a;
    a.mode = choice (pArpMode);
    a.octaves = choice (pArpOctaves);
    a.length = choice (pArpLength);
    a.stepBeats = dsp::syncedBeats (choice (pArpRate), choice (pArpMod));
    a.gate = p[pArpGate];
    a.swing = p[pArpSwing];
    a.latch = flag (pArpLatch);
    for (int i = 0; i < kArpSteps; ++i)
    {
        a.state[i] = choice (pArpStep + i);
        a.velocity[i] = p[pArpVel + i];
    }
    arp.set (a);

    volumeTarget = dsp::dbToGain (p[pVolume]);
}

void Engine::render (float* left, float* right, int n, const MidiEvent* events, int numEvents, const dsp::HostTempo& host) noexcept
{
    tempo = host;
    blockPpq = host.ppq;
    apply();
    arp.setClock (host.playing && host.hasPpq, host.ppq, host.bpm / (60.0 * fs));
    if (firstBlock)
    {
        volume = volumeTarget;
        firstBlock = false;
    }

    const double inputDb = p[pInputLevel];
    const double inputGain = inputDb > -59.9 ? dsp::dbToGain (inputDb) : 0.0;
    const double smooth = 1.0 - std::exp (-1.0 / (0.005 * fs));
    int next = 0, pos = 0;
    while (pos < n)
    {
        blockPos = pos;
        while (next < numEvents && events[next].offset <= pos)
            handle (events[next++]);
        if (arpRunning)
            arp.process (*this);

        const bool tick = counter % kControl == 0;
        int len = std::min (n - pos, kControl - (int) (counter % kControl));
        if (next < numEvents)
            len = std::min (len, events[next].offset - pos);
        if (arpRunning)
            len = arp.samplesToNext (len);

        double inL[kControl] = {}, inR[kControl] = {};
        bool input = false;
        if (inputGain > 0.0)
            for (int i = 0; i < len; ++i)
            {
                inL[i] = inputGain * left[pos + i];
                inR[i] = inputGain * right[pos + i];
                input = input || std::abs (inL[i]) > 1.0e-6 || std::abs (inR[i]) > 1.0e-6;
            }
        if (input)
        {
            needsControl = needsControl || sleeping;
            sleeping = false;
            quiet = 0;
        }

        bool any = false;
        for (const auto& v : voices)
            any = any || v.active();

        double mixL[kControl] = {}, mixR[kControl] = {};
        if (sleeping && ! any)
        {
            std::fill (left + pos, left + pos + len, 0.0f);
            std::fill (right + pos, right + pos + len, 0.0f);
        }
        else
        {
            if (tick || needsControl)
            {
                needsControl = false;
                globalControl();
                for (auto& v : voices)
                    if (v.env[0].active())
                        control (v, false);
            }
            for (auto& v : voices)
                if (v.active())
                    renderVoice (v, mixL, mixR, len);

            if (inputGain > 0.0)
            {
                if (flag (pInputFilter))
                {
                    float a[kControl], b[kControl];
                    for (int i = 0; i < len; ++i)
                    {
                        a[i] = (float) inL[i];
                        b[i] = (float) inR[i];
                    }
                    inputFilter.process (0, a, len);
                    inputFilter.process (1, b, len);
                    for (int i = 0; i < len; ++i)
                    {
                        inL[i] = a[i];
                        inR[i] = b[i];
                    }
                }
                for (int i = 0; i < len; ++i)
                {
                    mixL[i] += inL[i];
                    mixR[i] += inR[i];
                }
            }
            for (int i = 0; i < len; ++i)
            {
                volume += smooth * (volumeTarget - volume);
                mixL[i] *= volume;
                mixR[i] *= volume;
            }
            fx.process (mixL, mixR, len);

            double peak = 0.0;
            for (int i = 0; i < len; ++i)
            {
                if (killing)
                    killGain = std::max (0.0, killGain - 1.0 / (0.005 * fs));
                const double a = mixL[i] * killGain, b = mixR[i] * killGain;
                left[pos + i] = (float) a;
                right[pos + i] = (float) b;
                peak = std::max ({ peak, std::abs (a), std::abs (b) });
            }
            if (! std::isfinite (peak))
            {
                reset();
                std::fill (left, left + n, 0.0f);
                std::fill (right, right + n, 0.0f);
                return;
            }

            // nothing playing and nothing left in the effects: rest
            quiet = ! any && ! input && peak < 2.0e-5 ? quiet + len : 0;
            if (quiet > (int) (fx.memorySeconds() * fs) || (killing && killGain <= 0.0 && ! any))
            {
                sleeping = true;
                killing = false;
                killGain = 1.0;
                fx.reset();
                inputFilter.reset();
            }
        }

        // the free running LFOs keep time
        for (int i = 0; i < kLfoCount; ++i)
            globalLfo[i].advance (globalRate[i] * len, len, flag (lfo (i, lOneShot)));
        if (arpRunning)
            arp.advance (len);
        counter += (std::uint64_t) len;
        pos += len;
    }
    while (next < numEvents)
        handle (events[next++]);

    std::uint8_t heard[128] = {};
    for (const auto& v : voices)
        if (v.active() && v.env[0].active() && (! v.releasing() || v.env[0].get() > 0.05))
            heard[v.note & 127] = 1;
    for (int i = 0; i < 128; ++i)
        shown[(size_t) i].store (heard[i], std::memory_order_relaxed);
}
} // namespace ofx::synth
