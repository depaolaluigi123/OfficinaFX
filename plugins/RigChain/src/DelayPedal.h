// OfficinaFX Rig Chain - delay pedal. GPLv3.
#pragma once

#include "DrivePedals.h"

#include <ofx/dsp/DelayBlocks.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>

namespace ofx::rigchain
{
/** The colouration of one echo path: the Character of the delay pedals. */
struct EchoColour
{
    static constexpr int kDigital = 0, kDrive = 1, kTape = 2, kBbd = 3, kLoFi = 4;
    /** Corner of the tone low-pass of a character (Tone in the middle). */
    static double baseHz (int character) noexcept
    {
        // the bucket brigade has its own anti-alias and reconstruction filters: the tone stays out of their way
        static constexpr double hz[5] = { 7000.0, 2200.0, 3500.0, 12000.0, 7000.0 };
        return hz[character];
    }
    void prepare (double fs) noexcept
    {
        low.set (fs, 100.0);
        bbd.prepare (fs);
        lofi.prepare (fs);
        top.set (fs, 7000.0);
        reset();
    }
    void reset() noexcept
    {
        top.reset();
        low.reset();
        bbd.reset();
        lofi.reset();
    }
    void setTop (double fs, double hz) noexcept { top.set (fs, hz); }
    /** `delaySamples`: the delay time of this path. */
    double process (double x, int character, double delaySamples) noexcept
    {
        const double y = top.lp (x);
        switch (character)
        {
            case kDrive: return std::tanh (y);
            case kTape: return low.hp (std::tanh (y));
            case kBbd: return bbd.process (y, delaySamples);
            case kLoFi: return lofi.process (y);
            default: return y;
        }
    }
    Pole top, low;
    dsp::BbdStage bbd;
    dsp::LoFiStage lofi;
};

/** Six modes (single, ping-pong, four head tape echo, magnetic drum echo, diffused, oil can),
    five characters for the three that are plain delay lines, reverse, and a sine modulation. */
class DelayPedal : public Pedal
{
public:
    static constexpr double kMaxSeconds = 4.0; ///< as in the delay plugin
    enum Mode { kSingle = 0, kPingPong, kTapeHeads, kDrum, kDiffuse, kOilCan };
    /** Knobs of the drum (volumes and pans: of the tape too), after the modulation ones. */
    static constexpr int kRecordKnob = 12, kVolumeKnob = 13, kPanKnob = 17, kDrumHeads = 4;
    static constexpr int kMonoKnob = 21; ///< the modulation moves both channels together
    static bool hasHeads (int mode) noexcept { return mode == kTapeHeads || mode == kDrum; } ///< with volume and pan
    static bool isMachine (int mode) noexcept { return mode == kTapeHeads || mode == kDrum || mode == kOilCan; }

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        // backwards playback reads up to twice the delay time (plus wow and modulation)
        for (auto& d : line)
            d.prepare ((int) ((2.0 * kMaxSeconds + 0.05) * fs) + 8);
        wow.prepare (fs);
        wow.setFrequency (0.8);
        for (auto* k : { &feedback, &dry, &wet })
            k->prepare (fs);
        glide = 1.0 - std::exp (-1.0 / (0.08 * fs));
        fadeStep = 1.0 / (0.010 * fs);
        reverseStep = 1.0 / (0.030 * fs);
        modStep = 1.0 / (0.050 * fs);
        spreadStep = 0.25 / (0.5 * fs); // slow: the read position moves with it
        shortStep = 1.0 / (0.030 * fs);
        headGlide = 1.0 - std::exp (-1.0 / (0.030 * fs));
        for (int c = 0; c < 2; ++c)
        {
            colour[c].prepare (fs);
            backwards[c].prepare (fs);
            diffuser[c].prepare (fs, 4, 3.0);
            diffuser[c].setGain (0.75 * kDiffusion);
            oilTop[c].prepare (fs);
            oilLow[c].set (fs, 150.0);
        }
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        for (int c = 0; c < 2; ++c)
        {
            colour[c].reset();
            backwards[c].reset();
            diffuser[c].reset();
            oilTop[c].reset();
            oilLow[c].reset();
        }
        wow.reset();
        for (auto* k : { &feedback, &dry, &wet })
            k->reset();
        current = -1.0;
        turn = modPhase = 0.0;
        fade = 1.0;
        first = true;
    }

    /** Delay in seconds asked by the knobs: the beat (the Time knob, or the host's quarter note) times
        the subdivision, never more than kMaxSeconds. */
    static double delaySeconds (const float* k, const dsp::HostTempo& t) noexcept
    {
        const auto& info = pedalInfo (Delay);
        const double beat = stepIndex (info.knobs[1], k[1]) == 1 ? 60.0 / std::max (1.0, t.bpm)
                                                                : 0.001 * knobValue (info.knobs[0], k[0]);
        const int division = stepIndex (info.knobs[6], k[6]);
        return std::min (kMaxSeconds, beat * dsp::syncedBeats (division / 3, division % 3));
    }

    void setKnobs (const float* k, const dsp::HostTempo& t) override
    {
        const auto& info = pedalInfo (Delay);
        target = std::max (2.0, delaySeconds (k, t) * fs);
        if (current < 0.0)
            current = target;
        feedback.set (0.95 * k[2]);
        toneKnob = (double) k[3] - 0.5;
        dry.set (std::min (1.0, 2.0 * (1.0 - k[4])));
        wet.set (std::min (1.0, 2.0 * k[4]));
        wantedMode = stepIndex (info.knobs[5], k[5]);
        const int chosen = stepIndex (info.knobs[7], k[7]);
        if (chosen != character && ! first)
            for (auto& c : colour)
            {
                c.bbd.reset();
                c.lofi.reset();
            }
        character = chosen;
        reverseWanted = stepIndex (info.knobs[8], k[8]) == 1;
        modWanted = stepIndex (info.knobs[9], k[9]) == 1;
        monoWanted = stepIndex (info.knobs[kMonoKnob], k[kMonoKnob]) == 1;
        modRate = knobValue (info.knobs[10], k[10]);
        modDepth = knobValue (info.knobs[11], k[11]) * 0.001 * fs;
        shortWanted = stepIndex (info.knobs[kRecordKnob], k[kRecordKnob]) == 0;
        for (int h = 0; h < kDrumHeads; ++h)
        {
            // balance pan law, unity at the centre (exactly: both channels stay the same)
            const double pan = 0.01 * knobValue (info.knobs[kPanKnob + h], k[kPanKnob + h]);
            const bool centred = std::abs (pan) < 1.0e-6;
            const double a = (pan + 1.0) * dsp::kPi * 0.25;
            volumeTarget[h] = 0.01 * knobValue (info.knobs[kVolumeKnob + h], k[kVolumeKnob + h]);
            panTarget[0][h] = centred ? 1.0 : 1.4142135623730951 * std::cos (a);
            panTarget[1][h] = centred ? 1.0 : 1.4142135623730951 * std::sin (a);
        }
        if (first)
        {
            mode = wantedMode;
            reverseMix = reverseWanted ? 1.0 : 0.0;
            modMix = modWanted ? 1.0 : 0.0;
            modSpread = monoWanted ? 0.0 : 0.25;
            snapHeads();
            first = false;
        }
        setTone();
    }

    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            // the farther the last head of a machine, the slower: its read position moves as fast in all of them
            current += glide / lastHeadSpan (mode) * (target - current);
            if (std::abs (target - current) < 1.0e-3)
                current = target;

            // a new mode: fade the echoes out, change, fade in (the lines keep their content)
            if (wantedMode != mode)
            {
                fade -= fadeStep;
                if (fade <= 0.0)
                {
                    mode = wantedMode;
                    snapHeads();
                    // the diffusers need some signal in them before they can be heard: wait 120 ms
                    fade = mode == kDiffuse ? -12.0 : 0.0;
                    for (int c = 0; c < 2; ++c)
                    {
                        colour[c].reset();
                        backwards[c].reset();
                        diffuser[c].reset();
                        oilTop[c].reset();
                        oilLow[c].reset();
                    }
                    setTone();
                }
            }
            else
                fade = std::min (1.0, fade + fadeStep);

            // modulation: a sine, the right channel a quarter cycle ahead; in mono both move together, so
            // that their sum has no moving comb filter (a flanger)
            modMix = modWanted ? std::min (1.0, modMix + modStep) : std::max (0.0, modMix - modStep);
            modSpread = monoWanted ? std::max (0.0, modSpread - spreadStep) : std::min (0.25, modSpread + spreadStep);
            double mod[2] = { 0.0, 0.0 };
            if (modMix > 0.0)
            {
                modPhase += modRate / fs;
                modPhase -= std::floor (modPhase);
                for (int c = 0; c < 2; ++c)
                    mod[c] = modMix * modDepth * std::sin (dsp::kTwoPi * (modPhase + modSpread * c));
            }

            if (isMachine (mode))
                processHeads (l[i], r[i], mod);
            else
                processLine (l[i], r[i], mod);
        }
    }

private:
    static constexpr double kDiffusion = 0.6;

    void snapHeads() noexcept
    {
        shortMix = shortWanted ? 1.0 : 0.0;
        for (int h = 0; h < kDrumHeads; ++h)
        {
            volume[h] = volumeTarget[h];
            for (int c = 0; c < 2; ++c)
                panGain[c][h] = panTarget[c][h];
        }
    }

    void glideHeads() noexcept
    {
        auto glideTo = [this] (double& v, double to)
        {
            v += headGlide * (to - v);
            if (std::abs (to - v) < 1.0e-6)
                v = to;
        };
        for (int h = 0; h < kDrumHeads; ++h)
        {
            glideTo (volume[h], volumeTarget[h]);
            for (int c = 0; c < 2; ++c)
                glideTo (panGain[c][h], panTarget[c][h]);
        }
        shortMix = shortWanted ? std::min (1.0, shortMix + shortStep) : std::max (0.0, shortMix - shortStep);
    }

    void setTone() noexcept
    {
        const bool own = isMachine (mode);
        const double base = mode == kTapeHeads ? 3500.0 : mode == kDrum ? 5000.0 : mode == kOilCan ? 2600.0
                                                                                   : EchoColour::baseHz (character);
        // the bright characters have a wider Tone range
        const double span = ! own && character != EchoColour::kDrive && character != EchoColour::kTape ? 2.8 : 2.0;
        const double hz = base * std::pow (2.0, toneKnob * span);
        for (auto& c : colour)
            c.setTop (fs, hz);
        for (auto& f : oilTop)
            f.set (dsp::SvfFilter::Mode::LowPass, std::min (hz, 0.45 * fs), 0.7071);
    }

    double readLine (int c, double d) const noexcept
    {
        return line[c].read (std::clamp (d, 1.0, (2.0 * kMaxSeconds + 0.04) * fs));
    }

    void processLine (float& l, float& r, const double* mod) noexcept
    {
        const bool canReverse = mode == kSingle || mode == kPingPong;
        double wobble = 0.0;
        if (character == EchoColour::kTape)
            wobble = 0.0006 * fs * (1.0 + wow.next());
        const double d = current + wobble;
        const double fb = feedback.next(), dg = dry.next(), wg = wet.next();
        const double in[2] = { l, r };
        reverseMix = reverseWanted && canReverse ? std::min (1.0, reverseMix + reverseStep)
                                                 : std::max (0.0, reverseMix - reverseStep);

        double echo[2];
        for (int c = 0; c < 2; ++c)
        {
            // the diffusers delay by the sum of their lengths on average: read that much earlier
            const int spread = mode == kDiffuse ? dsp::setDiffusionLengths (diffuser[c], fs, current, c == 1) : 0;
            // the read happens before the write of this sample: a delay of d reads d - 1
            echo[c] = readLine (c, d + mod[c] - spread - 1.0);
            if (reverseMix > 0.0)
            {
                const double back = backwards[c].process (line[c], target, wobble + mod[c]);
                echo[c] += reverseMix * (back - echo[c]);
            }
            else
                backwards[c].reset();
        }
        if (mode == kDiffuse)
        {
            for (int c = 0; c < 2; ++c)
                echo[c] = diffuser[c].process (echo[c]);
            const double angle = 0.35 * kDiffusion, co = std::cos (angle), si = std::sin (angle);
            const double left = co * echo[0] - si * echo[1];
            echo[1] = si * echo[0] + co * echo[1];
            echo[0] = left;
        }
        for (int c = 0; c < 2; ++c)
            echo[c] = colour[c].process (echo[c], character, current) * std::max (0.0, fade);

        if (mode == kPingPong) // the mono input enters on the left and bounces
        {
            line[0].write (0.5 * (in[0] + in[1]) + fb * echo[1]);
            line[1].write (fb * echo[0]);
        }
        else
            for (int c = 0; c < 2; ++c)
                line[c].write (in[c] + fb * echo[c]);
        for (auto& x : line)
            x.advance();
        l = (float) (dg * in[0] + wg * echo[0]);
        r = (float) (dg * in[1] + wg * echo[1]);
    }

    /** Tape and magnetic drum (four heads) and oil can (two). The tape heads and, from the short record
        head, the drum heads play at 1/2, 1, 3/2 and 2 times the delay time; from the long record head, two
        delay times farther, at 5/2 .. 4. The oil can ends at the delay time. The tone
        is applied to what gets recorded, so that every pass is coloured once, whichever head plays it. */
    /** Time of the last head (of the drum: from its long record head) over the delay time. */
    static double lastHeadSpan (int mode) noexcept { return mode == kTapeHeads ? 2.0 : mode == kDrum ? 4.0 : 1.0; }

    void processHeads (float& l, float& r, const double* mod) noexcept
    {
        static const double tapeNorm = 1.0 / std::sqrt (1.0 + 0.64 + 0.4225 + 0.25); // of the default volumes
        const bool drum = mode == kDrum, oil = mode == kOilCan;
        const int heads = oil ? 2 : 4;
        // the last head: the lines hold 8 s
        const double reach = std::min (current * lastHeadSpan (mode), 2.0 * kMaxSeconds * fs);
        double wobble;
        if (oil) // watery vibrato locked to the rotation of the disc
        {
            turn += 0.75 / std::max (2.0, current);
            turn -= std::floor (turn);
            wobble = fs * (0.0011 * std::sin (dsp::kTwoPi * turn) + 0.0004 * std::sin (3.0 * dsp::kTwoPi * turn + 1.0));
        }
        else
            wobble = (drum ? 0.00008 : 0.0006) * fs * (1.0 + wow.next());
        const double fb = feedback.next(), dg = dry.next(), wg = wet.next();
        const double gain = std::max (0.0, fade);
        const double in[2] = { l, r };
        // the oil can keeps some charge of the previous turn; it is taken out of the heads' share of the loop
        const double residue = oil ? std::min (fb, 0.25 * (1.0 - fb)) : 0.0;
        if (! oil)
            glideHeads();
        double echo[2];
        for (int c = 0; c < 2; ++c)
        {
            double sum = 0.0, panned = 0.0, last = 0.0;
            for (int h = 0; h < heads; ++h)
            {
                if (drum)
                {
                    // the wow grows with the distance from the long record head, whichever head records
                    const double far = (double) (h + 5) / 8.0, near = (double) (h + 1) / 8.0;
                    auto readFrom = [&] (double share)
                    { return readLine (c, reach * share + wobble * far + mod[c] - 1.0); };
                    double y;
                    if (shortMix <= 0.0)
                        y = readFrom (far);
                    else if (shortMix >= 1.0)
                        y = readFrom (near);
                    else
                    {
                        const double atLong = readFrom (far);
                        y = atLong + shortMix * (readFrom (near) - atLong);
                    }
                    last = y;
                    panned += volume[h] * panGain[c][h] * y;
                }
                else
                {
                    const double share = (double) (h + 1) / heads;
                    // the wow grows with the distance from the record head
                    const double y = readLine (c, (reach + wobble) * share + mod[c] - 1.0);
                    sum += y;
                    last = y;
                    panned += oil ? y : volume[h] * panGain[c][h] * y;
                }
            }
            echo[c] = panned * (oil || drum ? 1.0 / std::sqrt ((double) heads) : tapeNorm) * gain;
            // tape and drum: only the last head feeds the loop, so the repeats do not pile up on each other
            double y = in[c] + (oil ? (fb - residue) * sum / heads : fb * last) * gain;
            if (oil)
                y += residue * gain * readLine (c, current / 0.75 - 1.0);
            double toned;
            if (oil)
                toned = oilLow[c].hp (oilTop[c].process (std::tanh (1.6 * y) / 1.6));
            else
                toned = colour[c].low.hp (std::tanh (colour[c].top.lp (y)));
            // the tone comes and goes with the mode: no step is recorded, which a head would play later
            y = gain < 1.0 ? y + gain * (toned - y) : toned;
            line[c].write (y);
        }
        for (auto& x : line)
            x.advance();
        l = (float) (dg * in[0] + wg * echo[0]);
        r = (float) (dg * in[1] + wg * echo[1]);
    }

    double fs = 44100.0, current = -1.0, target = 2.0, glide = 0.0;
    double turn = 0.0, toneKnob = 0.0;
    double fade = 1.0, fadeStep = 0.001;
    double reverseMix = 0.0, reverseStep = 0.001;
    double modSpread = 0.25, spreadStep = 1.0e-5; ///< lead of the right channel in cycles
    double modMix = 0.0, modStep = 0.001, modPhase = 0.0, modRate = 0.5, modDepth = 0.0;
    int mode = 0, wantedMode = 0, character = 0;
    double shortMix = 0.0, shortStep = 0.001, headGlide = 0.0;
    double volume[kDrumHeads] = {}, volumeTarget[kDrumHeads] = {};
    double panGain[2][kDrumHeads] = {}, panTarget[2][kDrumHeads] = {};
    bool reverseWanted = false, modWanted = false, monoWanted = false, shortWanted = false, first = true;
    dsp::FractionalDelay line[2];
    EchoColour colour[2];
    dsp::ReverseReader backwards[2];
    dsp::Diffuser diffuser[2];
    dsp::SvfFilter oilTop[2];
    Pole oilLow[2];
    dsp::Lfo wow;
    Knob feedback, dry, wet;
};
} // namespace ofx::rigchain
