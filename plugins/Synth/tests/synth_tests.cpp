// OfficinaFX Synth - tests of the processor. GPLv3.
#include "SynthTestKit.h"

#include <chrono>

using namespace synthtest;
using ofxtest::nullDb;
using ofxtest::peakLinear;
using ofxtest::rmsDb;
using ofxtest::rmsLinear;

namespace
{
double noteHz (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); }

size_t at (const Player& p, double seconds) { return (size_t) std::llround (seconds * p.fs); }

double maxStep (const Signal& s, size_t from, size_t to)
{
    double worst = 0.0;
    for (size_t i = from + 1; i < std::min (to, s.size()); ++i)
        worst = std::max (worst, (double) std::abs (s[i] - s[i - 1]));
    return worst;
}

/** A patch with every source and most effects. */
void rich (Player& p)
{
    for (int i = 0; i < kOscCount; ++i)
    {
        p.set (osc (i, oOn), 1);
        p.set (osc (i, oLevel), 0.5f);
    }
    p.set (osc (1, oWave), wPulse);
    p.set (osc (1, oShape), 0.4f);
    p.set (osc (1, oSemi), 7);
    p.set (osc (2, oWave), wTableSweep);
    p.set (osc (2, oShape), 0.3f);
    p.set (pUnison, 3);
    p.set (pSubOn, 1);
    p.set (pNoiseOn, 1);
    p.set (pNoiseLevel, 0.2f);
    p.set (pRotaryMix, 0.5f);
    p.set (pStringOn, 1);
    p.set (filter (1, fOn), 1);
    p.set (filter (0, fCutoff), 1500);
    p.set (filter (0, fReso), 0.4f);
    p.set (filter (0, fDrive), 0.2f);
    p.set (filter (1, fCutoff), 200);
    for (int on : { pDriveOn, pChorusOn, pPhaserOn, pRotaryOn, pDelayOn, pReverbOn })
        p.set (on, 1);
}

void chord (Player& p, double start, double end)
{
    for (int n : { 48, 55, 64 })
    {
        p.on (start, n);
        p.off (end, n);
    }
}
} // namespace

// ------------------------------------------------------------------------------------------ the usual ones
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin> ({ 600 }); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (ofxtest::Rig<Plugin>& r) { r.set ("input_level", 0.0f); });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }

OFX_TEST (identity)
{
    Player p;
    OFX_CHECK (p.rig.proc.acceptsMidi() && ! p.rig.proc.producesMidi());
    OFX_CHECK (p.rig.proc.getLatencySamples() == 0);
    OFX_CHECK (p.rig.proc.getTailLengthSeconds() >= 0.1);
}

OFX_TEST (silent_by_default)
{
    Player p;
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.5f);
    const auto out = p.run (0.3, { 480 }, &in);
    OFX_CHECK (peakLinear (out.l) == 0.0);
    p.set (pInputLevel, 0);
    const auto with = p.run (0.3, { 480 }, &in);
    OFX_CHECK (rmsDb (with.l) > -20.0);
}

OFX_TEST (sample_accurate_start)
{
    Player p;
    p.plain (wPulse);
    p.on (0.0123, 69);
    const auto out = p.run (0.1);
    size_t first = 0;
    while (first < out.l.size() && std::abs (out.l[first]) < 1.0e-6f)
        ++first;
    OFX_CHECK_NEAR ((double) first, (double) at (p, 0.0123), 3.0);
}

// ------------------------------------------------------------------------------------------ pitch and purity
OFX_TEST (tuning_of_every_wave)
{
    double worst = 0.0, worstSuper = 0.0;
    for (int wave = 0; wave < kNumWaves; ++wave)
    {
        if (wave == wNoise)
            continue;
        for (int note : { 24, 36, 45, 57, 69, 81, 93, 101 })
        {
            Player p;
            p.plain (wave);
            p.on (0.0, note);
            const auto out = p.run (1.6);
            const double expected = noteHz (note);
            const double hz = partialHz (out.l, at (p, 0.1), at (p, note < 40 ? 0.5 : 0.25), expected, p.fs);
            const double cents = 1200.0 * std::log2 (hz / expected);
            auto& kept = wave == wSuperSaw ? worstSuper : worst;
            if (std::abs (cents) > std::abs (kept))
                kept = cents;
            // the other saws of the super saw beat against the centre one at the lowest notes
            const double limit = wave == wSuperSaw ? (note < 50 ? 30.0 : 3.0) : 1.0;
            OFX_CHECK (std::abs (cents) < limit);
            if (std::abs (cents) >= limit)
                std::printf ("    wave %d note %d: %.3f cents\n", wave, note, cents);
        }
    }
    std::printf ("    worst tuning error: %.3f cents (super saw, detuned by design: %.2f)\n", worst, worstSuper);
}

OFX_TEST (tuning_of_the_string_and_the_master_tune)
{
    double worst = 0.0;
    for (int note : { 28, 40, 52, 64, 76, 88, 96 })
    {
        Player p;
        p.plain();
        p.set (osc (0, oOn), 0);
        p.set (pStringOn, 1);
        p.set (pStringDecay, 12);
        p.set (pStringBright, 0.6f);
        p.on (0.0, note);
        const auto out = p.run (1.6);
        const double hz = partialHz (out.l, at (p, 0.05), at (p, note < 40 ? 0.4 : 0.2), noteHz (note), p.fs);
        const double cents = 1200.0 * std::log2 (hz / noteHz (note));
        if (std::abs (cents) > std::abs (worst))
            worst = cents;
        OFX_CHECK (std::abs (cents) < 1.5);
    }
    std::printf ("    worst string tuning error: %.3f cents\n", worst);

    Player p;
    p.plain();
    p.set (pTune, 50);
    p.on (0.0, 69);
    const auto out = p.run (1.0);
    OFX_CHECK_NEAR (partialHz (out.l, at (p, 0.1), at (p, 0.2), 452.89, p.fs), 440.0 * std::pow (2.0, 50.0 / 1200.0), 0.1);
}

OFX_TEST (aliasing_up_to_midi_96)
{
    static const char* names[] = { "sine", "triangle", "saw", "pulse", "organ", "bell", "vocal", "sweep", "digital", "hollow", "super", "noise" };
    for (int wave = 0; wave < wSuperSaw; ++wave)
    {
        double worst = -300.0;
        for (float shape : { 0.0f, 0.7f })
            for (int note : { 62, 79, 89, 96 })
            {
                Player p;
                p.plain (wave);
                p.set (osc (0, oShape), shape);
                p.on (0.0, note);
                const auto out = p.run (0.6);
                const auto power = spectrum (out.l, at (p, 0.1), 14);
                const double f0 = noteHz (note), step = p.fs / 16384.0;
                double top = 0.0, stray = 1.0e-30;
                for (size_t i = 0; i < power.size(); ++i)
                    top = std::max (top, power[i]);
                for (size_t i = 8; i < power.size(); ++i)
                {
                    const double hz = i * step;
                    // the bell's side bands sit at |1 + 3.5 k| times the note
                    double nearest = std::abs (hz - f0 * std::round (hz / f0));
                    if (wave == wBell)
                    {
                        nearest = 1.0e9;
                        for (int k = -8; k <= 8; ++k)
                            nearest = std::min (nearest, std::abs (hz - f0 * std::abs (1.0 + 3.5 * k)));
                    }
                    if (nearest > 6.0 * step && hz < 20000.0)
                        stray = std::max (stray, power[i]);
                }
                worst = std::max (worst, 10.0 * std::log10 (stray / top));
            }
        std::printf ("    aliasing %-9s %.1f dB\n", names[wave], worst);
        OFX_CHECK (worst < -60.0);
    }
}

OFX_TEST (cross_modulation_and_sync)
{
    const auto render = [] (int param, float value, float ratio)
    {
        Player p;
        p.plain();
        p.set (osc (1, oLevel), 0);
        p.set (osc (1, oOn), 1);
        p.set (osc (1, oSemi), ratio);
        p.set (param, value);
        p.on (0.0, 57);
        return p.run (0.5).l;
    };
    const auto clean = render (pSync, 0, 7);
    for (int param : { pSync, pFm21, pRing })
    {
        const auto changed = render (param, 1, 7);
        OFX_CHECK (nullDb (changed, clean) > -20.0);
        OFX_CHECK (ofxtest::isBounded (changed, 2.0f));
    }
    // a synced oscillator repeats with its master
    Player p;
    p.plain (wSaw);
    p.set (osc (0, oSemi), 7);
    p.set (osc (1, oOn), 1);
    p.set (osc (1, oLevel), 0);
    p.set (pSync, 1);
    p.on (0.0, 57);
    const auto out = p.run (1.0);
    OFX_CHECK_NEAR (partialHz (out.l, at (p, 0.1), at (p, 0.2), 220.0, p.fs), 220.0, 0.2);
    const auto power = spectrum (out.l, at (p, 0.1), 14);
    double top = 0.0, stray = 1.0e-30;
    const double step = p.fs / 16384.0;
    for (size_t i = 8; i < power.size(); ++i)
    {
        top = std::max (top, power[i]);
        if (std::abs (i * step - 220.0 * std::round (i * step / 220.0)) > 6.0 * step && i * step < 20000.0)
            stray = std::max (stray, power[i]);
    }
    std::printf ("    aliasing of hard sync at A3: %.1f dB\n", 10.0 * std::log10 (stray / top));
    OFX_CHECK (10.0 * std::log10 (stray / top) < -50.0);
}

OFX_TEST (sub_noise_unison)
{
    Player p;
    p.plain();
    p.set (osc (0, oOn), 0);
    p.set (pSubOn, 1);
    p.set (pSubOctave, 1);
    p.on (0.0, 69);
    OFX_CHECK_NEAR (partialHz (p.run (1.0).l, at (p, 0.1), at (p, 0.2), 110.0, p.fs), 110.0, 0.1);

    double tilt[3];
    for (int type = 0; type < 3; ++type)
    {
        Player n;
        n.plain();
        n.set (osc (0, oOn), 0);
        n.set (pNoiseOn, 1);
        n.set (pNoiseType, (float) type);
        n.set (pNoiseColour, 0.2f);
        n.on (0.0, 60);
        const auto out = n.run (0.6);
        const auto power = spectrum (out.l, at (n, 0.1), 14);
        tilt[type] = bandDb (power, n.fs, 4000, 8000) - bandDb (power, n.fs, 250, 500);
        OFX_CHECK (rmsDb (out.l, at (n, 0.1)) > -40.0);
    }
    OFX_CHECK (tilt[0] > 9.0);           // white: four octaves up, 12 dB more per band
    OFX_CHECK (tilt[1] < tilt[0] - 8.0); // pink
    OFX_CHECK (tilt[2] < tilt[0] - 8.0); // coloured, dark side

    Player u;
    u.plain (wSaw);
    u.set (pUnison, 7);
    u.set (pUniWidth, 1);
    u.on (0.0, 57);
    const auto wide = u.run (0.5);
    OFX_CHECK (nullDb (wide.l, wide.r) > -12.0);
    OFX_CHECK (rmsDb (wide.l, at (u, 0.1)) > -30.0);
}

// ------------------------------------------------------------------------------------------ envelopes
OFX_TEST (envelope_times)
{
    Player p;
    p.plain (wPulse);
    p.set (env (0, eDelay), 100);
    p.set (env (0, eAttack), 100);
    p.set (env (0, eHold), 100);
    p.set (env (0, eDecay), 100);
    p.set (env (0, eSustain), 0.25f);
    p.set (env (0, eRelease), 200);
    p.set (env (0, eCurve), 0);
    p.on (0.0, 81);
    p.off (0.7, 81);
    const auto out = p.run (1.2);
    const auto level = [&] (double t) { return peakLinear (out.l, at (p, t - 0.003), at (p, t + 0.003)); };
    const double full = level (0.25);
    OFX_CHECK (level (0.09) < 1.0e-6);
    OFX_CHECK_NEAR (level (0.15) / full, 0.5, 0.06);  // middle of the attack
    OFX_CHECK_NEAR (level (0.35) / full, 0.625, 0.06); // middle of the decay
    OFX_CHECK_NEAR (level (0.6) / full, 0.25, 0.04);
    OFX_CHECK_NEAR (level (0.8) / full, 0.125, 0.03); // middle of the release
    OFX_CHECK (level (0.93) < 1.0e-4);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0);

    // the curve bends the segments
    ofx::synth::EnvShape straight, bent;
    straight.set (1000.0, 0, 100, 0, 100, 0, 100, 0.0);
    bent.set (1000.0, 0, 100, 0, 100, 0, 100, 0.8);
    ofx::synth::Envelope a, b;
    a.gateOn (straight);
    b.gateOn (bent);
    for (int i = 0; i < 50; ++i)
        a.next (straight), b.next (bent);
    OFX_CHECK (b.get() > a.get() + 0.1);
}

// ------------------------------------------------------------------------------------------ filters
OFX_TEST (every_filter_type)
{
    const auto bands = [] (int type, float cutoff, float reso, float drive)
    {
        Player p;
        p.plain();
        p.set (osc (0, oOn), 0);
        p.set (pNoiseOn, 1);
        p.set (pNoiseLevel, 0.5f);
        p.set (filter (0, fOn), type >= 0 ? 1.0f : 0.0f);
        p.set (filter (0, fType), (float) std::max (0, type));
        p.set (filter (0, fCutoff), cutoff);
        p.set (filter (0, fReso), reso);
        p.set (filter (0, fDrive), drive);
        p.on (0.0, 60);
        const auto out = p.run (0.8);
        OFX_CHECK (ofxtest::isBounded (out.l, 4.0f));
        const auto power = spectrum (out.l, at (p, 0.1), 15);
        return std::array<double, 4> { bandDb (power, p.fs, 60, 200), bandDb (power, p.fs, 900, 1100),
                                       bandDb (power, p.fs, 6000, 12000), rmsDb (out.l, at (p, 0.1)) };
    };
    const auto flat = bands (-1, 1000, 0, 0);
    const auto rel = [&] (const std::array<double, 4>& b, int i) { return b[(size_t) i] - flat[(size_t) i]; };
    const auto lp12 = bands (ftLp12, 1000, 0.1f, 0), lp24 = bands (ftLp24, 1000, 0.1f, 0);
    OFX_CHECK (rel (lp12, 2) < -25.0 && rel (lp12, 0) > -2.0);
    OFX_CHECK (rel (lp24, 2) < rel (lp12, 2) - 15.0);
    const auto hp12 = bands (ftHp12, 1000, 0.1f, 0), hp24 = bands (ftHp24, 1000, 0.1f, 0);
    OFX_CHECK (rel (hp12, 0) < -25.0 && rel (hp12, 2) > -2.0);
    OFX_CHECK (rel (hp24, 0) < rel (hp12, 0) - 15.0);
    const auto bp = bands (ftBandPass, 1000, 0.5f, 0);
    OFX_CHECK (rel (bp, 0) < -12.0 && rel (bp, 2) < -12.0 && rel (bp, 1) > rel (bp, 0) + 12.0);
    const auto notch = bands (ftNotch, 1000, 0.0f, 0);
    OFX_CHECK (rel (notch, 1) < -12.0 && rel (notch, 0) > -2.0);
    const auto comb = bands (ftComb, 1000, 0.9f, 0);
    OFX_CHECK (rel (comb, 1) > rel (comb, 0) + 6.0);
    const auto formant = bands (ftFormant, 100, 0.6f, 0);
    OFX_CHECK (rel (formant, 1) > rel (formant, 2) + 10.0);
    const auto ladder = bands (ftLadder, 1000, 0.1f, 0);
    OFX_CHECK (rel (ladder, 2) < -35.0 && rel (ladder, 0) > -8.0);
    OFX_CHECK (std::abs (bands (ftLadder, 1000, 0.1f, 1.0f)[3] - ladder[3]) > 1.0);
    for (int type = 0; type < kNumFilterTypes; ++type)
        bands (type, 20000, 1.0f, 1.0f); // bounded at the extremes
}

OFX_TEST (filter_routing_key_and_envelope)
{
    const auto render = [] (const std::function<void (Player&)>& setup)
    {
        Player p;
        p.plain (wSaw);
        p.set (filter (0, fOn), 1);
        p.set (filter (1, fOn), 1);
        p.set (filter (0, fCutoff), 600);
        p.set (filter (1, fCutoff), 900);
        setup (p);
        p.on (0.0, 57);
        return p.run (0.4).l;
    };
    const auto serial = render ([] (Player&) {});
    const auto parallel = render ([] (Player& p) { p.set (pRouting, rParallel); });
    const auto direct = render ([] (Player& p) { p.set (pRouting, rPerSource), p.set (osc (0, oRoute), toOutput); });
    const auto second = render ([] (Player& p) { p.set (pRouting, rPerSource), p.set (osc (0, oRoute), toFilter2); });
    OFX_CHECK (nullDb (parallel, serial) > -20.0);
    OFX_CHECK (rmsDb (direct) > rmsDb (serial) + 3.0);
    OFX_CHECK (nullDb (second, serial) > -20.0);
    OFX_CHECK (nullDb (render ([] (Player& p) { p.set (filter (0, fKey), 1.0f); }), serial) > -30.0);
    OFX_CHECK (rmsDb (render ([] (Player& p) { p.set (filter (0, fEnv), 0.6f), p.set (env (1, eSustain), 1); })) > rmsDb (serial) + 1.0);
}

// ------------------------------------------------------------------------------------------ modulation
OFX_TEST (every_matrix_destination)
{
    const auto render = [] (int dest, float amount)
    {
        Player p;
        rich (p);
        p.route (0, sMacro1, dest, amount);
        if (dest >= dLfoRate1 && dest <= dLfoRate4)
            p.route (1, sLfo1 + (dest - dLfoRate1), dPitch, 0.2f);
        p.set (pMacro, 1);
        chord (p, 0.0, 0.5);
        return p.run (0.8);
    };
    for (int dest = dPitch; dest < kNumDests; ++dest)
    {
        // pans and positions move the sides
        const auto a = render (dest, 0.0f), b = render (dest, dest == dLevel1 + 0 ? -0.5f : 0.6f);
        const double difference = std::max (nullDb (b.l, a.l), nullDb (b.r, a.r));
        OFX_CHECK (difference > -46.0);
        if (difference <= -46.0)
            std::printf ("    destination %d changes only %.1f dB\n", dest, difference);
        OFX_CHECK (ofxtest::isBounded (b.l, 4.0f));
    }
}

OFX_TEST (every_matrix_source_and_via)
{
    const auto render = [] (int source, float amount, int via = sNone, float macro2 = 0.0f)
    {
        Player p;
        p.plain (wSaw);
        p.route (0, source, dPitch, amount);
        p.set (matrix (0, mVia), (float) via);
        p.set (pMacro, 1);
        p.set (pMacro + 1, source == sMacro2 ? 1.0f : macro2);
        p.set (pMacro + 2, 1);
        p.set (pMacro + 3, 1);
        p.set (env (1, eSustain), 0.7f);
        p.set (env (2, eSustain), 0.6f);
        p.cc (0.01, 1, 90);
        p.at (0.01, juce::MidiMessage::channelPressureChange (1, 80));
        p.at (0.01, juce::MidiMessage::pitchWheel (1, 12000));
        p.on (0.02, 72);
        return p.run (0.5).l;
    };
    const auto base = render (sNone, 0.0f);
    for (int source = sLfo1; source < kNumSources; ++source)
    {
        const double difference = nullDb (render (source, 0.4f), base);
        OFX_CHECK (difference > -30.0);
        if (difference <= -30.0)
            std::printf ("    source %d changes only %.1f dB\n", source, difference);
    }
    OFX_CHECK (nullDb (render (sMacro1, 0.4f, sMacro2, 0.0f), base) < -80.0);
    OFX_CHECK (nullDb (render (sMacro1, 0.4f, sMacro2, 1.0f), render (sMacro1, 0.4f)) < -80.0);

    // polyphonic aftertouch moves only its own note
    const auto touched = [] (int note)
    {
        Player p;
        p.plain();
        p.route (0, sAftertouch, dPitch, 0.5f);
        p.on (0.0, 69);
        p.at (0.01, juce::MidiMessage::aftertouchChange (1, note, 127));
        const auto out = p.run (1.0).l;
        const auto power = spectrum (out, at (p, 0.1), 15);
        return bandDb (power, p.fs, 870, 890) - bandDb (power, p.fs, 430, 450);
    };
    OFX_CHECK (touched (40) < -40.0); // another key: nothing moves
    OFX_CHECK (touched (69) > 40.0);  // its own key: an octave up
}

OFX_TEST (lfo_follows_the_host)
{
    Player p;
    p.plain();
    p.set (lfo (0, lWave), 4); // square
    p.set (lfo (0, lSync), 1);
    p.set (lfo (0, lDiv), 4); // one cycle per beat
    p.set (lfo (0, lPerVoice), 0);
    p.route (0, sLfo1, dAmp, 1.0f);
    p.withClock (90.0);
    p.on (0.3, 81);
    const auto out = p.run (3.0);
    const double beat = 60.0 / 90.0;
    for (int b = 1; b < 4; ++b)
    {
        const double high = peakLinear (out.l, at (p, (b + 0.1) * beat), at (p, (b + 0.4) * beat));
        const double low = peakLinear (out.l, at (p, (b + 0.6) * beat), at (p, (b + 0.9) * beat));
        OFX_CHECK (high > 0.1 && low < 0.01);
    }

    // free running: the rate of the knob, and dotted and triplet values
    const auto period = [] (int modifier)
    {
        Player q;
        q.plain();
        q.set (lfo (0, lWave), 4);
        q.set (lfo (0, lSync), 1);
        q.set (lfo (0, lDiv), 3); // an eighth
        q.set (lfo (0, lMod), (float) modifier);
        q.route (0, sLfo1, dAmp, 1.0f);
        q.on (0.0, 81);
        const auto o = q.run (2.0);
        size_t i = at (q, 0.01);
        while (i + 100 < o.l.size() && peakLinear (o.l, i, i + 100) > 0.05)
            i += 10;
        while (i + 100 < o.l.size() && peakLinear (o.l, i, i + 100) < 0.05)
            i += 10;
        return (double) (i + 100) / q.fs;
    };
    OFX_CHECK_NEAR (period (0), 0.25, 0.006);
    OFX_CHECK_NEAR (period (1), 0.375, 0.006);
    OFX_CHECK_NEAR (period (2), 0.1667, 0.006);
}

// ------------------------------------------------------------------------------------------ playing
OFX_TEST (stealing_and_retrigger_do_not_click)
{
    Player p;
    p.plain();
    p.set (pVoices, 2);
    p.set (env (0, eAttack), 1);
    for (int i = 0; i < 12; ++i)
        p.on (0.1 * i + 0.013, 48 + 5 * (i % 5));
    p.on (1.31, 48);
    p.on (1.3101, 53);
    const auto out = p.run (1.5);
    const double amplitude = peakLinear (out.l);
    const double steady = 2.0 * ofxtest::kTestPi * noteHz (68) / p.fs * amplitude;
    OFX_CHECK (maxStep (out.l, 0, out.l.size()) < 1.6 * steady);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 2);
}

OFX_TEST (mono_legato_priority_glide)
{
    const auto pitchAt = [] (int mode, int priority, float glide, int glideMode, double when)
    {
        Player p;
        p.plain();
        p.set (pMode, (float) mode);
        p.set (pPriority, (float) priority);
        p.set (pGlide, glide);
        p.set (pGlideMode, (float) glideMode);
        p.set (env (0, eAttack), 100);
        p.on (0.0, 57);
        p.on (0.5, 69);
        p.on (1.0, 62);
        p.off (1.5, 62);
        p.off (2.0, 69);
        const auto out = p.run (2.6);
        OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 1);
        double best = 0.0, hz = 0.0;
        for (int n : { 57, 62, 69 })
        {
            const Signal part (out.l.begin() + (long) at (p, when), out.l.begin() + (long) at (p, when + 0.2));
            const auto power = spectrum (part, 0, 13);
            const double e = bandDb (power, p.fs, noteHz (n) - 12, noteHz (n) + 12);
            if (best == 0.0 || e > best)
                best = e, hz = n;
        }
        return (int) hz;
    };
    OFX_CHECK (pitchAt (vmMono, prLast, 0, 0, 0.6) == 69);
    OFX_CHECK (pitchAt (vmMono, prLast, 0, 0, 1.1) == 62);
    OFX_CHECK (pitchAt (vmMono, prLast, 0, 0, 1.6) == 69);
    OFX_CHECK (pitchAt (vmMono, prLast, 0, 0, 2.1) == 57);
    OFX_CHECK (pitchAt (vmMono, prLow, 0, 0, 1.1) == 57);
    OFX_CHECK (pitchAt (vmLegato, prHigh, 0, 0, 1.1) == 69);

    // legato keeps the envelope, mono starts it again
    const auto dip = [] (int mode)
    {
        Player p;
        p.plain();
        p.set (pMode, (float) mode);
        p.set (env (0, eDecay), 100);
        p.set (env (0, eSustain), 0.2f);
        p.on (0.0, 69);
        p.on (0.5, 76);
        const auto out = p.run (0.8);
        return peakLinear (out.l, at (p, 0.5), at (p, 0.53)) / peakLinear (out.l, at (p, 0.4), at (p, 0.5));
    };
    OFX_CHECK (dip (vmLegato) < 1.3);
    OFX_CHECK (dip (vmMono) > 2.5);

    Player g;
    g.plain();
    g.set (pGlide, 1000);
    g.on (0.0, 57);
    g.off (0.1, 57);
    g.on (0.5, 69);
    const auto out = g.run (2.0);
    OFX_CHECK_NEAR (partialHz (out.l, at (g, 0.99), at (g, 0.02), noteHz (63), g.fs), noteHz (63), 8.0);
    OFX_CHECK_NEAR (partialHz (out.l, at (g, 1.6), at (g, 0.1), 440.0, g.fs), 440.0, 0.3);
}

OFX_TEST (sustain_pedal_and_messages)
{
    for (int mode : { vmPoly, vmMono })
    {
        Player p;
        p.plain();
        p.set (pMode, (float) mode);
        p.cc (0.0, 64, 127);
        p.on (0.01, 60);
        p.off (0.1, 60);
        p.cc (0.5, 64, 0);
        const auto out = p.run (1.0);
        OFX_CHECK (rmsDb (out.l, at (p, 0.3), at (p, 0.5)) > -30.0);
        OFX_CHECK (peakLinear (out.l, at (p, 0.6), at (p, 1.0)) < 1.0e-5);
    }
    Player p;
    p.plain();
    p.on (0.0, 60);
    p.on (0.0, 64);
    p.cc (0.3, 123, 0);
    OFX_CHECK (peakLinear (p.run (0.8).l, at (p, 0.4)) < 1.0e-5);

    // the channel filter
    Player c;
    c.plain();
    c.set (pChannel, 3);
    c.on (0.0, 60, 100, 2);
    OFX_CHECK (peakLinear (c.run (0.2).l) == 0.0);
    c.on (0.3, 60, 100, 3);
    OFX_CHECK (peakLinear (c.run (0.2).l) > 0.05);
}

OFX_TEST (per_channel_bend)
{
    Player p;
    p.plain();
    p.set (pBendRange, 12);
    p.at (0.0, juce::MidiMessage::pitchWheel (2, 16383));
    p.at (0.0, juce::MidiMessage::pitchWheel (3, 0));
    p.on (0.01, 57, 100, 1);
    p.on (0.01, 62, 100, 2);
    p.on (0.01, 74, 100, 3);
    const auto out = p.run (1.2);
    OFX_CHECK_NEAR (partialHz (out.l, at (p, 0.1), at (p, 0.25), noteHz (57), p.fs), noteHz (57), 0.2);
    OFX_CHECK_NEAR (partialHz (out.l, at (p, 0.1), at (p, 0.25), noteHz (74), p.fs), noteHz (74), 0.3); // 62 up
    const auto power = spectrum (out.l, at (p, 0.1), 15);
    OFX_CHECK (bandDb (power, p.fs, noteHz (62) - 5, noteHz (62) + 5) > bandDb (power, p.fs, 345, 355) + 30.0); // 74 down
    OFX_CHECK (bandDb (power, p.fs, noteHz (62) - 5, noteHz (62) + 5) > bandDb (power, p.fs, 1000, 1100) + 30.0);
}

OFX_TEST (no_hanging_notes_under_random_midi)
{
    std::mt19937 rng (5);
    for (int round = 0; round < 12; ++round)
    {
        Player p;
        p.plain();
        p.set (pVoices, (float) (1 + rng() % 8));
        p.set (pMode, (float) (round % 3));
        p.set (pPriority, (float) (rng() % 3));
        const bool useArp = round % 4 == 3;
        p.set (pArpOn, useArp ? 1.0f : 0.0f);
        double t = 0.0;
        for (int i = 0; i < 400; ++i)
        {
            t += 0.001 * (double) (rng() % 8);
            const int note = 36 + (int) (rng() % 12), channel = 1 + (int) (rng() % 3);
            switch (rng() % 10)
            {
                case 0: p.cc (t, 64, (int) (rng() % 128), channel); break;
                case 1: p.at (t, juce::MidiMessage::pitchWheel (channel, (int) (rng() % 16384))); break;
                case 2: case 3: case 4: case 5: p.on (t, note, 1 + (int) (rng() % 127), channel); break;
                default: p.off (t, note, channel); break;
            }
        }
        // then every key and pedal is let go
        for (int channel = 1; channel <= 3; ++channel)
        {
            for (int note = 36; note < 48; ++note)
                p.off (t + 0.01, note, channel);
            p.cc (t + 0.02, 64, 0, channel);
        }
        // switches moved while it plays
        p.run (t * 0.5, { 64, 333 });
        if (round % 2 == 0)
        {
            p.set (pMode, (float) (rng() % 3));
            p.set (pVoices, 2);
            p.set (pArpOn, (float) (rng() % 2));
        }
        p.run (t * 0.5 + 0.5, { 480, 1, 127 });
        OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0);
        if (p.rig.proc.getEngine().activeVoices() != 0)
            std::printf ("    round %d leaves %d voices\n", round, p.rig.proc.getEngine().activeVoices());
    }
}

OFX_TEST (bypass_does_not_leave_notes)
{
    Player p;
    p.plain();
    p.on (0.0, 60);
    p.run (0.1);
    p.rig.set ("bypass", 1.0f);
    p.off (0.15, 60);
    p.run (0.2);
    p.rig.set ("bypass", 0.0f);
    const auto out = p.run (0.3);
    OFX_CHECK (peakLinear (out.l, at (p, 0.1)) < 1.0e-5);
}

OFX_TEST (arpeggiator_on_the_host_grid)
{
    const auto onsets = [] (const Player& p, const Signal& s)
    {
        std::vector<double> times;
        size_t quiet = 1000;
        for (size_t i = 0; i < s.size(); ++i)
        {
            if (std::abs (s[i]) > 0.02f)
            {
                if (quiet > (size_t) (0.01 * p.fs))
                    times.push_back ((double) i / p.fs);
                quiet = 0;
            }
            else
                ++quiet;
        }
        return times;
    };
    const auto make = [] (Player& p)
    {
        p.plain (wPulse);
        p.set (pArpOn, 1);
        p.set (env (0, eAttack), 0.5f);
        p.set (env (0, eRelease), 3);
        p.set (pArpGate, 0.5f);
    };
    {
        Player p;
        make (p);
        p.withClock (100.0);
        chord (p, 0.0, 2.6);
        const auto out = p.run (2.6, { 512 });
        const auto t = onsets (p, out.l);
        const double step = 0.25 * 0.6;
        OFX_CHECK (t.size() >= 16);
        double worst = 0.0;
        for (size_t i = 0; i < std::min<size_t> (16, t.size()); ++i)
            worst = std::max (worst, std::abs (t[i] - step * (double) i));
        std::printf ("    arpeggiator onset error: %.2f ms\n", 1000.0 * worst);
        OFX_CHECK (worst < 0.002);
    }
    {
        // swing delays every second step; a tie joins two, a rest is silent
        Player p;
        make (p);
        p.withClock (120.0);
        p.set (pArpSwing, 0.5f);
        p.set (pArpStep + 2, stepRest);
        p.set (pArpStep + 4, stepTie);
        p.on (0.0, 60);
        const auto out = p.run (0.75);
        const auto t = onsets (p, out.l);
        OFX_CHECK (t.size() == 4); // steps 0, 1, 3 and 5
        if (t.size() >= 3)
        {
            OFX_CHECK_NEAR (t[1], 0.15625, 0.002);
            OFX_CHECK_NEAR (t[2], 0.40625, 0.002);
        }
        OFX_CHECK (peakLinear (out.l, at (p, 0.47), at (p, 0.51)) > 0.05); // step 4 goes on into the tie
    }
    {
        // every mode, octaves, latch
        for (int mode = 0; mode <= arpChord; ++mode)
        {
            Player p;
            make (p);
            p.set (pArpMode, (float) mode);
            p.set (pArpOctaves, 3);
            p.set (pArpLatch, 1);
            chord (p, 0.0, 0.2);
            const auto out = p.run (1.5);
            OFX_CHECK (rmsDb (out.l, at (p, 1.0)) > -35.0);
            p.set (pArpLatch, 0);
            const auto after = p.run (0.5);
            OFX_CHECK (peakLinear (after.l, at (p, 0.2)) < 1.0e-5);
        }
    }
    {
        // the first notes going up
        Player p;
        make (p);
        chord (p, 0.0, 1.0);
        const auto out = p.run (0.5);
        for (int i = 0; i < 3; ++i)
        {
            const int note = i == 0 ? 48 : i == 1 ? 55 : 64;
            const Signal part (out.l.begin() + (long) at (p, 0.125 * i + 0.002), out.l.begin() + (long) at (p, 0.125 * i + 0.06));
            const double hz = partialHz (part, 0, part.size() * 3 / 4, noteHz (note), p.fs);
            OFX_CHECK_NEAR (hz, noteHz (note), noteHz (note) * 0.01);
        }
    }
}

// ------------------------------------------------------------------------------------------ effects
OFX_TEST (every_effect_and_their_order)
{
    const auto render = [] (const std::function<void (Player&)>& setup)
    {
        Player p;
        p.plain (wSaw);
        setup (p);
        chord (p, 0.0, 0.3);
        return p.run (0.8);
    };
    const auto dry = render ([] (Player&) {});
    for (int on : { pDriveOn, pEqOn, pChorusOn, pPhaserOn, pFlangerOn, pTremOn, pRotaryOn, pDelayOn, pReverbOn, pCompOn, pWidthOn })
    {
        const auto wet = render ([on] (Player& p)
        {
            p.set (on, 1);
            p.set (pEqMid, 9);
            p.set (pCompThreshold, -30);
            p.set (pWidthAmount, 2);
            p.set (pUnison, 2);
        });
        const auto reference = render ([] (Player& p) { p.set (pUnison, 2); });
        const double difference = std::max (nullDb (wet.l, reference.l), nullDb (wet.r, reference.r));
        OFX_CHECK (difference > -30.0);
        if (difference <= -30.0)
            std::printf ("    effect switch %d changes only %.1f dB\n", on, difference);
        OFX_CHECK (ofxtest::isBounded (wet.l, 4.0f));
    }
    OFX_CHECK (peakLinear (dry.l, (size_t) (0.5 * ofxtest::sampleRate())) < 1.0e-5);

    const auto ordered = [&] (bool driveFirst)
    {
        return render ([driveFirst] (Player& p)
        {
            p.set (pDriveOn, 1);
            p.set (pDriveAmount, 0.8f);
            p.set (pDelayOn, 1);
            p.set (pDelaySync, 0);
            p.set (pDelayTime, 120);
            p.set (pFxOrder + 0, driveFirst ? fxDrive : fxDelay);
            p.set (pFxOrder + 1, driveFirst ? fxDelay : fxDrive);
        });
    };
    OFX_CHECK (nullDb (ordered (true).l, ordered (false).l) > -30.0);

    // a slot repeated: every effect still runs once
    const auto repeated = render ([] (Player& p)
    {
        p.set (pDriveOn, 1);
        p.set (pDelayOn, 1);
        for (int i = 0; i < kNumFx; ++i)
            p.set (pFxOrder + i, fxWidth);
    });
    OFX_CHECK (nullDb (repeated.l, dry.l) > -20.0);
}

OFX_TEST (delay_follows_tempo_and_limiter_holds)
{
    Player p;
    p.plain (wPulse);
    p.set (pDelayOn, 1);
    p.set (pDelayMod, 0);
    p.set (pDelayDiv, 4);
    p.set (pDelayPingPong, 0);
    p.set (pDelayMix, 1);
    p.withClock (150.0);
    p.on (0.0, 81);
    p.off (0.05, 81);
    const auto out = p.run (0.8);
    OFX_CHECK (peakLinear (out.l, at (p, 0.2), at (p, 0.39)) < 1.0e-4);
    OFX_CHECK (peakLinear (out.l, at (p, 0.401), at (p, 0.43)) > 0.05);

    Player l;
    l.set (pVolume, 6);
    l.set (pUnison, 7);
    l.set (pVoices, 16);
    for (int i = 0; i < 16; ++i)
        l.on (0.0, 36 + 3 * i, 127);
    const auto loud = l.run (0.6);
    OFX_CHECK (peakLinear (loud.l) <= std::pow (10.0, -1.0 / 20.0) + 1.0e-4);
}

// ------------------------------------------------------------------------------------------ engine
OFX_TEST (determinism_over_block_sizes)
{
    const auto render = [] (std::vector<int> blocks)
    {
        Player p;
        rich (p);
        p.set (pFlangerOn, 1);
        p.set (pTremOn, 1);
        p.set (pCompOn, 1);
        p.route (0, sLfo1, dCutoff1, 0.3f);
        p.route (1, sLfo3, dPan, 0.6f);
        p.route (2, sEnv3, dShape2, 0.5f);
        p.set (pSync, 1);
        p.set (pGlide, 60);
        chord (p, 0.0111, 0.4);
        p.on (0.2003, 71);
        p.off (0.5, 71);
        p.cc (0.25, 64, 127);
        p.cc (0.6, 64, 0);
        return p.run (1.2, std::move (blocks));
    };
    const auto a = render ({ 64 });
    for (const auto& blocks : { std::vector<int> { 4096 }, std::vector<int> { 2048, 1, 3000, 17 } })
    {
        const auto b = render (blocks);
        const double d = std::max (nullDb (b.l, a.l), nullDb (b.r, a.r));
        std::printf ("    block size null: %.1f dB\n", d);
        OFX_CHECK (d < -80.0);
    }
}

OFX_TEST (all_sound_off_and_sleep)
{
    Player p;
    rich (p);
    chord (p, 0.0, 5.0);
    p.cc (0.5, 120, 0);
    const auto out = p.run (1.0);
    OFX_CHECK (peakLinear (out.l, at (p, 0.52)) == 0.0);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0);
    OFX_CHECK (p.rig.proc.getEngine().asleep());
    p.on (1.1, 60);
    OFX_CHECK (peakLinear (p.run (0.3).l) > 0.02);

    // after the tails the engine rests
    Player q;
    q.set (pDelayOn, 1);
    q.set (pReverbOn, 1);
    q.on (0.0, 60);
    q.off (0.2, 60);
    q.run (12.0);
    OFX_CHECK (q.rig.proc.getEngine().asleep());
    q.rig.proc.reset();
    OFX_CHECK (peakLinear (q.run (0.2).l) == 0.0);
}

OFX_TEST (keyboard_of_the_editor)
{
    Player p;
    p.rig.proc.keyFromEditor (60, 0.8f);
    OFX_CHECK (peakLinear (p.run (0.2).l) > 0.05);
    OFX_CHECK (p.rig.proc.isSounding (60));
    p.rig.proc.keyFromEditor (60, 0.0f);
    p.run (1.0);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0 && ! p.rig.proc.isSounding (60));
}

// ------------------------------------------------------------------------------------------ presets and cost
OFX_TEST (presets_loudness)
{
    double lowest = 100.0, highest = -200.0;
    const int count = Player().rig.proc.getPresets().getNumFactory();
    OFX_CHECK (count <= 12);
    for (int i = 0; i < count; ++i)
    {
        Player p;
        p.rig.proc.getPresets().loadPreset (i);
        const auto name = p.rig.proc.getPresets().getCurrentName();
        const int base = name == "Bass" ? -24 : 0;
        for (int bar = 0; bar < 2; ++bar)
            for (int n : { 48 + base, 60 + base, 64 + base, 67 + base })
            {
                if ((name == "Bass" || name == "Lead") && n != 60 + base)
                    continue;
                p.on (1.0 * bar, n, 100);
                p.off (1.0 * bar + 0.9, n);
            }
        const auto out = p.run (2.0);
        // the loudest 400 ms
        double best = -200.0;
        const size_t window = at (p, 0.4);
        for (size_t a = 0; a + window <= out.l.size(); a += window / 4)
            best = std::max (best, 10.0 * std::log10 (0.5 * (std::pow (rmsLinear (out.l, a, a + window), 2.0)
                                                             + std::pow (rmsLinear (out.r, a, a + window), 2.0)) + 1.0e-20));
        const double peak = std::max (ofxtest::peakDb (out.l), ofxtest::peakDb (out.r));
        std::printf ("    preset %-10s %.1f dBFS rms, peak %.1f\n", name.toRawUTF8(), best, peak);
        lowest = std::min (lowest, best);
        highest = std::max (highest, best);
        OFX_CHECK (peak <= -5.5); // room for what comes after
    }
    std::printf ("    spread %.1f dB\n", highest - lowest);
    OFX_CHECK (highest - lowest <= 6.0);
}

OFX_TEST (cpu)
{
    if (ofxtest::skipCpuCheck())
        return;
    const auto load = [] (const std::function<void (Player&)>& setup, bool notes)
    {
        double best = 1.0e9;
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            Player p (48000.0);
            setup (p);
            if (notes)
                for (int i = 0; i < 8; ++i)
                    p.on (0.0, 40 + 5 * i);
            p.run (0.2);
            const auto t0 = std::chrono::steady_clock::now();
            p.run (2.0, { 256 });
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 2.0);
            OFX_CHECK (! notes || p.rig.proc.getEngine().activeVoices() == 8);
        }
        return 100.0 * best;
    };
    const double plain = load ([] (Player&) {}, true);
    const double full = load ([] (Player& p)
    {
        for (int i = 0; i < kOscCount; ++i)
            p.set (osc (i, oOn), 1);
        p.set (pUnison, 4);
        p.set (filter (1, fOn), 1);
        for (int on : { pDriveOn, pEqOn, pChorusOn, pPhaserOn, pFlangerOn, pTremOn, pRotaryOn, pDelayOn, pReverbOn, pCompOn, pWidthOn })
            p.set (on, 1);
        p.route (0, sLfo1, dCutoff1, 0.3f);
    }, true);
    const double heavy = load ([] (Player& p)
    {
        rich (p);
        p.set (pUnison, 7);
        p.set (osc (0, oWave), wSuperSaw);
    }, true);
    const double idle = load ([] (Player& p) { p.set (pReverbOn, 1); }, false);
    std::printf ("    cpu at 48 kHz: default 8 notes %.2f %%, full patch %.2f %%, super saw x 7 unison %.2f %%, idle %.3f %%\n",
                 plain, full, heavy, idle);
    OFX_CHECK (plain <= 40.0); // generous: these only catch a runaway cost
    OFX_CHECK (full <= 150.0);
    OFX_CHECK (idle <= 5.0);
}

OFX_TEST (editor)
{
    ofxtest::checkEditorRenders<Plugin>();

    // pictures of every page, at both sizes, when asked for
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isEmpty())
        return;
    static const char* pages[] = { "lfo", "matrix", "fx", "arp", "voices" };
    auto& t = ofx::core::Translations::get();
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        ofxtest::Rig<Plugin> rig;
        rig.proc.getPresets().loadPreset (rig.proc.getPresets().getNumFactory() > 1 ? 1 : 0);
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        auto* synth = dynamic_cast<SynthEditor*> (editor.get());
        OFX_CHECK (synth != nullptr);
        for (int page = 0; synth != nullptr && page < SynthEditor::kNumPages; ++page)
            for (int percent : { 100, 75 })
            {
                synth->showPage (page);
                synth->setSize (SynthEditor::kWidth * percent / 100, SynthEditor::kHeight * percent / 100);
                const auto image = synth->createComponentSnapshot (synth->getLocalBounds(), true, 1.0f);
                const auto file = juce::File (dir).getChildFile (juce::String ("synth_") + pages[page] + "_"
                                                                 + (language == ofx::Language::Italian ? "it" : "en") + "_"
                                                                 + juce::String (percent) + ".png");
                file.getParentDirectory().createDirectory();
                file.deleteFile();
                juce::FileOutputStream stream (file);
                if (stream.openedOk())
                    juce::PNGImageFormat().writeImageToStream (image, stream);
            }
    }
    t.setLanguage (ofx::Language::English, false);
}

OFX_TEST (no_offset_from_the_sources)
{
    const auto offset = [] (const std::function<void (Player&)>& setup)
    {
        Player p;
        p.plain();
        setup (p);
        p.on (0.0, 45);
        const auto out = p.run (2.0);
        // whole periods of 110 Hz (and of the 55 Hz sub)
        const size_t from = at (p, 0.5), length = at (p, 1.0);
        double sum = 0.0;
        for (size_t i = from; i < from + length; ++i)
            sum += out.l[i];
        return std::abs (sum) / (double) length / std::max (1.0e-9, rmsLinear (out.l, from, from + length));
    };
    for (int wave = 0; wave < wNoise; ++wave)
        for (float shape : { 0.0f, 0.3f, 1.0f })
        {
            const double d = offset ([&] (Player& p) { p.set (osc (0, oWave), (float) wave), p.set (osc (0, oShape), shape); });
            OFX_CHECK (d < 0.01);
            if (d >= 0.01)
                std::printf ("    wave %d shape %.1f: offset %.4f of the rms\n", wave, shape, d);
        }
    for (int sub = 0; sub < 3; ++sub)
    {
        const double d = offset ([&] (Player& p) { p.set (osc (0, oOn), 0), p.set (pSubOn, 1), p.set (pSubWave, (float) sub); });
        OFX_CHECK (d < 0.01);
        if (d >= 0.01)
            std::printf ("    sub %d: offset %.4f of the rms\n", sub, d);
    }
}

OFX_TEST (aliasing_of_cross_modulation_and_super_saw)
{
    /** Strongest line that belongs to no expected partial, in dB below the loudest one. */
    const auto stray = [] (const std::function<void (Player&)>& setup, int note, const std::vector<double>& ratios, double width)
    {
        Player p (48000.0);
        p.plain();
        setup (p);
        p.on (0.0, note);
        const auto out = p.run (0.6);
        const auto power = spectrum (out.l, at (p, 0.1), 14);
        const double step = p.fs / 16384.0;
        double top = 0.0, worst = 1.0e-30;
        for (double x : power)
            top = std::max (top, x);
        for (size_t i = 8; i < power.size() && i * step < 20000.0; ++i)
        {
            bool expected = false;
            for (double r : ratios)
            {
                const double f = noteHz (note) * r, k = std::round (i * step / f);
                expected = expected || std::abs (i * step - f * k) <= 6.0 * step + width * std::abs (k) * f;
            }
            if (! expected)
                worst = std::max (worst, power[i]);
        }
        return 10.0 * std::log10 (worst / top);
    };
    const auto two = [] (Player& p, int wave)
    {
        p.set (osc (0, oWave), (float) wave);
        p.set (osc (1, oOn), 1);
        p.set (osc (1, oWave), (float) wave);
        p.set (osc (1, oLevel), 0);
    };
    static const char* names[] = { "fm sine", "fm saw", "fm pulse", "ring sine", "ring saw", "sync sine", "sync saw",
                                   "sync pulse", "sync organ", "super saw", "fm organ", "fm table" };
    double worst[12];
    std::fill (std::begin (worst), std::end (worst), -300.0);
    int at_[12] = {};
    for (int note : { 45, 57, 69, 77, 81, 85, 89, 93, 96 })
    {
        const auto keep = [&] (int i, double db) { if (db > worst[i]) worst[i] = db, at_[i] = note; };
        for (float depth : { 0.3f, 0.6f, 1.0f })
        {
            const int waves[] = { wSine, wSaw, wPulse, wOrgan, wTableDigital };
            for (int w = 0; w < 5; ++w)
                keep (w < 3 ? w : w + 7, stray ([&] (Player& p) { two (p, waves[w]), p.set (pFm21, depth); }, note, { 1.0 }, 0.0));
        }
        keep (3, stray ([&] (Player& p) { two (p, wSine), p.set (pRing, 1), p.set (osc (0, oLevel), 0); }, note, { 1.0 }, 0.0));
        keep (4, stray ([&] (Player& p) { two (p, wSaw), p.set (pRing, 1), p.set (osc (0, oLevel), 0); }, note, { 1.0 }, 0.0));
        const int synced[] = { wSine, wSaw, wPulse, wOrgan };
        for (int w = 0; w < 4; ++w)
            keep (5 + w, stray ([&] (Player& p) { two (p, synced[w]), p.set (osc (0, oSemi), 7), p.set (pSync, 1); }, note, { 1.0 }, 0.0));
        std::vector<double> saws { 1.0 };
        for (double k : { -1.0, -0.62, -0.21, 0.19, 0.6, 0.97 })
            saws.push_back (1.0 + 0.004 * k);
        keep (9, stray ([] (Player& p) { p.set (osc (0, oWave), wSuperSaw); }, note, saws, 0.0005));
    }
    for (int i = 0; i < 12; ++i)
    {
        std::printf ("    aliasing %-10s %.1f dB (note %d)\n", names[i], worst[i], at_[i]);
        OFX_CHECK (worst[i] < -50.0);
    }
}

OFX_TEST (presets_balance_and_offset)
{
    const int count = Player().rig.proc.getPresets().getNumFactory();
    double worstDry = 0.0, worstWet = 0.0, worstOffset = 0.0;
    for (int i = 0; i < count; ++i)
    {
        double balance[2] = {};
        for (int dry = 0; dry < 2; ++dry)
        {
            Player p;
            p.rig.proc.getPresets().loadPreset (i);
            if (dry != 0) // a reverb tail is uneven on purpose, one way or the other from chord to chord
                p.set (pReverbOn, 0);
            for (int n : { 48, 55, 60, 64 })
                p.on (0.0, n);
            const auto out = p.run (12.0);
            balance[dry] = 20.0 * std::log10 (rmsLinear (out.l) / rmsLinear (out.r));
            double sum = 0.0;
            for (float x : out.l)
                sum += x;
            worstOffset = std::max (worstOffset, std::abs (sum) / (double) out.l.size());
            if (dry != 0)
                std::printf ("    preset %-10s L-R %5.2f dB, without reverb %5.2f dB\n",
                             p.rig.proc.getPresets().getCurrentName().toRawUTF8(), balance[0], balance[1]);
        }
        worstWet = std::max (worstWet, std::abs (balance[0]));
        worstDry = std::max (worstDry, std::abs (balance[1]));
    }
    std::printf ("    worst offset %.5f\n", worstOffset);
    OFX_CHECK (worstDry <= 0.5);
    OFX_CHECK (worstWet <= 1.0);
    OFX_CHECK (worstOffset < 0.001);
}

// ------------------------------------------------------------------------------------------ the editor under the mouse
namespace
{
juce::MouseEvent mouse (juce::Component& target, juce::Point<float> at, juce::Point<float> down, int flags = juce::ModifierKeys::leftButtonModifier,
                        int clicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (flags), juce::MouseInputSource::defaultPressure,
             juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
             juce::MouseInputSource::defaultTiltY, &target, &target, now, down, now, clicks, at != down };
}

template <typename T>
void collect (juce::Component& root, std::vector<T*>& out)
{
    if (auto* t = dynamic_cast<T*> (&root))
        out.push_back (t);
    for (auto* child : root.getChildren())
        collect (*child, out);
}

template <typename T>
std::vector<T*> all (juce::Component& root)
{
    std::vector<T*> out;
    collect (root, out);
    return out;
}

Section* sectionNamed (juce::Component& root, const juce::String& id)
{
    for (auto* s : all<Section> (root))
        if (s->getComponentID() == id)
            return s;
    return nullptr;
}
} // namespace

OFX_TEST (knobs_show_type_and_reset)
{
    Player p;
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.rig.proc.createEditor());
    const auto knobs = all<MiniKnob> (*editor);
    OFX_CHECK (knobs.size() > 100);
    for (auto* knob : knobs)
    {
        auto& slider = knob->getSlider();
        const auto centre = slider.getLocalBounds().getCentre().toFloat();
        const double initial = slider.getValue();
        OFX_CHECK (knob->shownText() == knob->nameText());
        knob->mouseEnter (mouse (*knob, centre, centre, 0));
        OFX_CHECK (knob->shownText() == knob->valueText() && knob->valueText().isNotEmpty());
        knob->mouseExit (mouse (*knob, centre, centre, 0));
        slider.mouseDown (mouse (slider, centre, centre));
        OFX_CHECK (knob->shownText() == knob->valueText());
        slider.mouseUp (mouse (slider, centre, centre));
        OFX_CHECK (knob->shownText() == knob->nameText());

        // right click opens the field; what it shows is read back, and a typed extreme is taken
        slider.mouseDown (mouse (slider, centre, centre, juce::ModifierKeys::rightButtonModifier));
        slider.mouseUp (mouse (slider, centre, centre, juce::ModifierKeys::rightButtonModifier));
        OFX_CHECK (slider.getEntry().isOpen());
        auto* field = slider.getEntry().getEditor();
        OFX_CHECK (field != nullptr);
        if (field == nullptr)
            continue;
        slider.setValue (slider.getMaximum(), juce::sendNotificationSync);
        const auto top = knob->valueText();
        slider.setValue (initial, juce::sendNotificationSync);
        field->setText (top, false);
        field->onReturnKey();
        const bool typed = std::abs (slider.getValue() - slider.getMaximum()) <= 0.005 * (slider.getMaximum() - slider.getMinimum());
        OFX_CHECK (typed && ! slider.getEntry().isOpen());
        if (! typed)
            std::printf ("    %s: typed \"%s\", got %f\n", knob->nameText().toRawUTF8(), top.toRawUTF8(), slider.getValue());

        // as the mouse delivers it: press, release, press, double click, release
        for (int click = 1; click <= 2; ++click)
        {
            slider.mouseDown (mouse (slider, centre, centre, juce::ModifierKeys::leftButtonModifier, click));
            if (click == 2)
                slider.mouseDoubleClick (mouse (slider, centre, centre, juce::ModifierKeys::leftButtonModifier, 2));
            slider.mouseUp (mouse (slider, centre, centre, juce::ModifierKeys::leftButtonModifier, click));
        }
        const bool reset = std::abs (slider.getValue() - initial) <= 1.0e-4 * (slider.getMaximum() - slider.getMinimum());
        OFX_CHECK (reset);
        if (! reset)
            std::printf ("    %s: double click gives %f, was %f, return %f %d\n", knob->nameText().toRawUTF8(), slider.getValue(), initial,
                         slider.getDoubleClickReturnValue(), (int) slider.isDoubleClickReturnEnabled());
    }
    std::printf ("    %d knobs\n", (int) knobs.size());
}

OFX_TEST (nothing_is_truncated)
{
    auto& t = ofx::core::Translations::get();
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        Player p;
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.rig.proc.createEditor());
        const auto fits = [language] (const juce::String& text, float size, float room, float squeeze, const char* what)
        {
            const float width = juce::Font (size).getStringWidthFloat (text) * squeeze;
            OFX_CHECK (width <= room);
            if (width > room)
                std::printf ("    %s %s \"%s\": %.0f in %.0f\n", language == ofx::Language::Italian ? "it" : "en", what,
                             text.toRawUTF8(), width, room);
        };
        for (auto* knob : all<MiniKnob> (*editor))
        {
            fits (knob->nameText(), 10.0f, (float) knob->getWidth(), 0.75f, "knob");
            auto& slider = knob->getSlider();
            const double initial = slider.getValue();
            for (double value : { slider.getMinimum(), slider.getMaximum() })
            {
                slider.setValue (value, juce::sendNotificationSync);
                fits (knob->valueText(), 10.0f, (float) knob->getWidth(), 0.75f, "value");
            }
            slider.setValue (initial, juce::sendNotificationSync);
        }
        for (auto* toggle : all<juce::ToggleButton> (*editor))
            if (toggle->getButtonText().isNotEmpty())
                fits (toggle->getButtonText(), 12.0f, (float) toggle->getWidth() - 2.0f - 29.0f - 5.0f, 1.0f, "switch");
        for (auto* box : all<juce::ComboBox> (*editor))
            for (int i = 0; i < box->getNumItems(); ++i)
                fits (box->getItemText (i), 12.0f, (float) box->getWidth() - 26.0f, 0.8f, "menu");
    }
    t.setLanguage (ofx::Language::English, false);
}

OFX_TEST (effects_reorder_by_arrows_and_drag)
{
    Player p;
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.rig.proc.createEditor());
    const auto order = [&p]
    {
        std::vector<int> o;
        for (int i = 0; i < kNumFx; ++i)
            o.push_back ((int) p.get (pFxOrder + i));
        return o;
    };
    auto* drive = sectionNamed (*editor, "choice.Drive");
    OFX_CHECK (drive != nullptr);
    if (drive == nullptr)
        return;
    const auto click = [drive] (const juce::String& id)
    {
        for (auto* b : all<juce::ArrowButton> (*drive))
            if (b->getComponentID() == id)
            {
                const auto c = b->getLocalBounds().getCentre().toFloat();
                juce::Component& target = *b; // the handlers are public there
                target.mouseEnter (mouse (*b, c, c, 0));
                target.mouseDown (mouse (*b, c, c));
                target.mouseUp (mouse (*b, c, c));
            }
    };
    const auto initial = order();
    const auto home = drive->getPosition();
    OFX_CHECK (initial[0] == fxDrive);
    click ("later");
    OFX_CHECK (order()[1] == fxDrive && order()[0] == initial[1]);
    OFX_CHECK (drive->getX() > home.x);
    click ("earlier");
    click ("earlier"); // already first: stays
    OFX_CHECK (order() == initial && drive->getPosition() == home);

    // the title dragged to the third place of the second row
    const juce::Point<float> from (100.0f, 10.0f);
    const auto to = from + juce::Point<float> (2.0f * 205.0f, 128.0f);
    drive->mouseDrag (mouse (*drive, to, from));
    drive->mouseUp (mouse (*drive, to, from));
    const auto dragged = order();
    OFX_CHECK (dragged[8] == fxDrive && dragged[0] == initial[1] && dragged[7] == initial[8]);
    // and back
    const juce::Point<float> back = from - juce::Point<float> (2.0f * 205.0f, 128.0f);
    drive->mouseDrag (mouse (*drive, back, from));
    drive->mouseUp (mouse (*drive, back, from));
    OFX_CHECK (order() == initial);
    // a click that does not move changes nothing
    drive->mouseUp (mouse (*drive, from, from));
    OFX_CHECK (order() == initial);
}

OFX_TEST (keyboard_under_the_mouse)
{
    Player p;
    p.plain();
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.rig.proc.createEditor());
    auto keyboards = all<Keyboard> (*editor);
    OFX_CHECK (keyboards.size() == 1);
    auto& keys = *keyboards[0];
    const auto event = [&] (int note, int from) { return mouse (keys, keys.pointFor (note), keys.pointFor (from)); };

    keys.mouseDown (event (60, 60));
    p.run (0.1);
    OFX_CHECK (p.rig.proc.isSounding (60));
    keys.mouseDrag (event (61, 60)); // a black key
    keys.mouseDrag (event (64, 60));
    p.run (0.3);
    OFX_CHECK (p.rig.proc.isSounding (64) && ! p.rig.proc.isSounding (60) && ! p.rig.proc.isSounding (61));
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 1);
    keys.mouseUp (event (64, 60));
    p.run (0.3);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0);

    // dragged off the keyboard
    keys.mouseDown (event (48, 48));
    keys.mouseDrag (mouse (keys, { 100.0f, -200.0f }, keys.pointFor (48)));
    p.run (0.3);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0);

    // long slides while no audio runs, then the editor is closed with a key held
    for (int round = 0; round < 6; ++round)
    {
        keys.mouseDown (event (36, 36));
        for (int n = 37; n <= 96; ++n)
            keys.mouseDrag (event (n, 36));
        keys.mouseUp (event (96, 36));
    }
    p.run (0.5);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0);
    keys.mouseDown (event (72, 72));
    p.run (0.1);
    editor.reset();
    p.run (0.3);
    OFX_CHECK (p.rig.proc.getEngine().activeVoices() == 0);
}

OFX_TEST (arpeggiator_steps_under_the_mouse)
{
    Player p;
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.rig.proc.createEditor());
    const auto steps = all<ArpStep> (*editor);
    OFX_CHECK ((int) steps.size() == kArpSteps);
    for (int i = 0; i < (int) steps.size(); ++i)
    {
        auto& s = *steps[(size_t) i];
        const juce::Point<float> button (37.0f, 18.0f);
        for (int expected : { (int) stepTie, (int) stepRest, (int) stepNote })
        {
            s.mouseDown (mouse (s, button, button));
            s.mouseUp (mouse (s, button, button));
            OFX_CHECK ((int) p.get (pArpStep + i) == expected);
        }
        const juce::Point<float> middle (37.0f, 85.0f), low (37.0f, 400.0f), high (37.0f, -50.0f);
        s.mouseDown (mouse (s, middle, middle));
        OFX_CHECK (p.get (pArpVel + i) > 0.3f && p.get (pArpVel + i) < 0.7f);
        s.mouseDrag (mouse (s, high, middle));
        OFX_CHECK_NEAR (p.get (pArpVel + i), 1.0f, 0.001f);
        s.mouseDrag (mouse (s, low, middle));
        OFX_CHECK_NEAR (p.get (pArpVel + i), 0.0f, 0.02f);
        s.mouseUp (mouse (s, low, middle));
    }
}
