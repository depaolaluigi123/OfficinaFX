#include "Effects.h"

#include "Units.h"

#include <ofx/dsp/TempoSync.h>

namespace ofx::synth
{
namespace
{
    constexpr double kMaxDelaySeconds = 4.0;
    constexpr int kOnParam[kNumFx] = { pDriveOn, pEqOn, pChorusOn, pPhaserOn, pFlangerOn, pTremOn, pRotaryOn,
                                       pDelayOn, pReverbOn, pCompOn, pWidthOn };
    double wrapPhase (double p) noexcept { return p - std::floor (p); }
    double mixOf (double value, double mod) noexcept { return std::clamp (value + mod, 0.0, 1.0); }
}

void Effects::prepare (double sampleRate)
{
    fs = sampleRate;
    oversampler.prepare (2, kChunk, fs < 80000.0 ? 4 : 2);
    driveBuffer.setSize (2, kChunk);
    for (int c = 0; c < 2; ++c)
    {
        chorusLine[c].prepare ((int) (0.04 * fs));
        flangerLine[c].prepare ((int) (0.015 * fs));
        rotaryLine[c].prepare ((int) (0.01 * fs));
        delayLine[c].prepare ((int) (kMaxDelaySeconds * fs) + 8);
        preLine[c].prepare ((int) (0.25 * fs));
    }
    fdn.prepare (fs, 8);
    for (int i = 0; i < kNumFx; ++i)
        order[(size_t) i] = wanted[(size_t) i] = i;
    reset();
}

void Effects::reset() noexcept
{
    for (int i = 0; i < kNumFx; ++i)
        clear (i);
    order = wanted;
    orderGain = 1.0;
    limiterGain = 1.0;
    first = true;
}

void Effects::clear (int fx) noexcept
{
    switch (fx)
    {
        case fxDrive:
            oversampler.reset();
            for (int c = 0; c < 2; ++c)
                driveLow[c] = driveDcIn[c] = driveDcOut[c] = 0.0;
            break;
        case fxEq:
            for (auto& channel : eqBand)
                for (auto& b : channel)
                    b.reset();
            break;
        case fxChorus:
            for (auto& l : chorusLine)
                l.reset();
            chorusPhase[0] = chorusPhase[1] = 0.0;
            break;
        case fxPhaser:
            std::memset (phaserState, 0, sizeof (phaserState));
            phaserLast[0] = phaserLast[1] = phaserPhase = 0.0;
            break;
        case fxFlanger:
            for (auto& l : flangerLine)
                l.reset();
            flangerLast[0] = flangerLast[1] = flangerPhase = 0.0;
            break;
        case fxTremolo:
            tremPhase = 0.0;
            tremGain[0] = tremGain[1] = 1.0;
            break;
        case fxRotary:
            for (auto& l : rotaryLine)
                l.reset();
            rotaryLow[0] = rotaryLow[1] = hornPhase = drumPhase = 0.0;
            break;
        case fxDelay:
            for (auto& l : delayLine)
                l.reset();
            delayLow[0] = delayLow[1] = 0.0;
            delayTime = 0.0;
            break;
        case fxReverb:
            fdn.reset();
            for (auto& l : preLine)
                l.reset();
            break;
        case fxComp: compEnvelope = 0.0; break;
        default: break;
    }
}

double Effects::memorySeconds() const noexcept
{
    return on[fxDelay] || fade[fxDelay] > 0.0 ? std::max (0.6, delayTarget / fs + 0.1) : 0.6;
}

void Effects::set (const float* params, const FxModulation& mod, double bpm) noexcept
{
    std::copy (params, params + kNumParams, p);
    m = mod;
    tempo = bpm;

    // the order: each effect once, repeated choices give way to the missing ones
    std::array<int, kNumFx> o {};
    std::array<bool, kNumFx> used {};
    int count = 0;
    for (int i = 0; i < kNumFx; ++i)
    {
        const int fx = std::clamp ((int) (p[pFxOrder + i] + 0.5f), 0, (int) kNumFx - 1);
        if (! used[(size_t) fx])
        {
            used[(size_t) fx] = true;
            o[(size_t) count++] = fx;
        }
    }
    for (int i = 0; i < kNumFx; ++i)
        if (! used[(size_t) i])
            o[(size_t) count++] = i;
    wanted = o;

    for (int i = 0; i < kNumFx; ++i)
        on[(size_t) i] = p[kOnParam[i]] > 0.5f;
    if (first)
    {
        order = wanted;
        for (int i = 0; i < kNumFx; ++i)
            fade[(size_t) i] = on[(size_t) i] ? 1.0 : 0.0;
    }

    if (on[fxEq])
    {
        const float v[4] = { p[pEqLow], p[pEqMid], p[pEqFreq], p[pEqHigh] };
        if (! std::equal (v, v + 4, eqValues))
        {
            std::copy (v, v + 4, eqValues);
            const auto low = dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 180.0, 0.707, v[0]);
            const auto mid = dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, v[2], 0.9, v[1]);
            const auto high = dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 4500.0, 0.707, v[3]);
            for (auto& channel : eqBand)
            {
                channel[0].setCoeffs (low);
                channel[1].setCoeffs (mid);
                channel[2].setCoeffs (high);
            }
        }
    }

    {
        double seconds = 0.001 * p[pDelayTime];
        if (p[pDelaySync] > 0.5f)
        {
            seconds = dsp::syncedBeats ((int) (p[pDelayDiv] + 0.5f), (int) (p[pDelayMod] + 0.5f)) * 60.0 / std::max (20.0, tempo);
        }
        delayTarget = std::clamp (seconds, 0.001, kMaxDelaySeconds) * fs;
    }

    if (on[fxReverb])
    {
        const float v[3] = { p[pReverbSize], p[pReverbDecay], p[pReverbDamp] };
        if (! std::equal (v, v + 3, reverbValues))
        {
            if (v[0] != reverbValues[0])
                fdn.setSize (0.4 + 1.4 * v[0]);
            std::copy (v, v + 3, reverbValues);
            fdn.setDecay (v[1] * 1.1, v[1], v[1] * (1.0 - 0.8 * v[2]));
        }
    }
    first = false;
}

void Effects::process (double* l, double* r, int n) noexcept
{
    const bool changing = order != wanted;
    const double step = 1.0 / (0.010 * fs);
    for (int slot = 0; slot < kNumFx; ++slot)
    {
        const int fx = order[(size_t) slot];
        double& f = fade[(size_t) fx];
        const double target = on[(size_t) fx] ? 1.0 : 0.0;
        if (f == 0.0 && target == 0.0)
            continue;
        if (f == 1.0 && target == 1.0)
        {
            run (fx, l, r, n);
            continue;
        }
        if (f == 0.0)
            clear (fx);
        double dryL[kChunk], dryR[kChunk];
        std::copy (l, l + n, dryL);
        std::copy (r, r + n, dryR);
        run (fx, l, r, n);
        for (int i = 0; i < n; ++i)
        {
            f = target > f ? std::min (target, f + step) : std::max (target, f - step);
            l[i] = dryL[i] + f * (l[i] - dryL[i]);
            r[i] = dryR[i] + f * (r[i] - dryR[i]);
        }
    }

    // a new order: down, swap, up
    for (int i = 0; i < n; ++i)
    {
        orderGain = changing ? std::max (0.0, orderGain - 4.0 * step) : std::min (1.0, orderGain + 4.0 * step);
        l[i] *= orderGain;
        r[i] *= orderGain;
    }
    if (changing && orderGain <= 0.0)
        order = wanted;

    limiter (l, r, n);
}

void Effects::run (int fx, double* l, double* r, int n) noexcept
{
    switch (fx)
    {
        case fxDrive: drive (l, r, n); break;
        case fxEq: eq (l, r, n); break;
        case fxChorus: chorus (l, r, n); break;
        case fxPhaser: phaser (l, r, n); break;
        case fxFlanger: flanger (l, r, n); break;
        case fxTremolo: tremolo (l, r, n); break;
        case fxRotary: rotary (l, r, n); break;
        case fxDelay: delay (l, r, n); break;
        case fxReverb: reverb (l, r, n); break;
        case fxComp: compressor (l, r, n); break;
        case fxWidth: width (l, r, n); break;
        default: break;
    }
}

void Effects::drive (double* l, double* r, int n) noexcept
{
    auto* io = driveBuffer.getArrayOfWritePointers();
    for (int i = 0; i < n; ++i)
    {
        io[0][i] = (float) l[i];
        io[1][i] = (float) r[i];
    }
    juce::dsp::AudioBlock<float> block (io, 2, (size_t) n);
    auto up = oversampler.upsample (block);
    const int type = (int) (p[pDriveType] + 0.5f);
    const double amount = std::clamp (p[pDriveAmount] + m.drive, 0.0, 1.0);
    const double gain = std::pow (10.0, 1.8 * amount);        // up to 36 dB
    const double out = 1.0 / std::sqrt (std::max (1.0, 0.5 * gain)); // about the same loudness
    const double mix = p[pDriveMix];
    for (size_t c = 0; c < up.getNumChannels(); ++c)
    {
        float* x = up.getChannelPointer (c);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const double v = gain * x[i];
            double y = 0.0;
            switch (type)
            {
                case 0: y = softSat (v); break;
                case 1: y = std::clamp (v, -0.8, 0.8); break;
                case 2: y = std::sin (std::clamp (v, -12.0, 12.0)); break;
                default: y = v >= 0.0 ? softSat (v) : 0.6 * softSat (v / 0.6); break;
            }
            x[i] = (float) (x[i] + mix * (out * y - x[i]));
        }
    }
    oversampler.downsample (block);
    const double a = 1.0 - std::exp (-kTwoPi * std::min (0.45 * fs, 600.0 * std::pow (33.0, (double) p[pDriveTone])) / fs);
    const double dc = std::exp (-kTwoPi * 8.0 / fs);
    for (int c = 0; c < 2; ++c)
    {
        double* d = c == 0 ? l : r;
        for (int i = 0; i < n; ++i)
        {
            driveLow[c] += a * (io[c][i] - driveLow[c]);
            const double y = driveLow[c] - driveDcIn[c] + dc * driveDcOut[c];
            driveDcIn[c] = driveLow[c];
            driveDcOut[c] = std::abs (y) < 1.0e-20 ? 0.0 : y;
            d[i] = y;
        }
    }
}

void Effects::eq (double* l, double* r, int n) noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        double* d = c == 0 ? l : r;
        for (auto& band : eqBand[c])
            for (int i = 0; i < n; ++i)
                d[i] = band.process (d[i]);
    }
}

void Effects::chorus (double* l, double* r, int n) noexcept
{
    const bool ensemble = p[pChorusMode] > 0.5f;
    const double depth = mixOf (p[pChorusDepth], m.chorusDepth), mix = p[pChorusMix];
    const double rate = p[pChorusRate] / fs, fast = 5.9 / fs;
    for (int i = 0; i < n; ++i)
    {
        chorusPhase[0] = wrapPhase (chorusPhase[0] + rate);
        chorusPhase[1] = wrapPhase (chorusPhase[1] + fast);
        for (int c = 0; c < 2; ++c)
        {
            double& x = c == 0 ? l[i] : r[i];
            auto& line = chorusLine[c];
            line.write (x);
            double wet = 0.0;
            if (ensemble)
                for (int v = 0; v < 3; ++v)
                {
                    const double offset = v / 3.0 + 0.17 * c;
                    const double ms = 11.0 + depth * (3.5 * std::sin (kTwoPi * (chorusPhase[0] + offset))
                                                      + 0.35 * std::sin (kTwoPi * (chorusPhase[1] + offset)));
                    wet += 0.5 * line.read (0.001 * ms * fs);
                }
            else
                wet = line.read (0.001 * (12.0 + depth * 5.0 * std::sin (kTwoPi * (chorusPhase[0] + 0.25 * c))) * fs);
            line.advance();
            x += mix * (wet - 0.5 * x);
        }
    }
}

void Effects::phaser (double* l, double* r, int n) noexcept
{
    const double depth = mixOf (p[pPhaserDepth], m.phaserDepth), feedback = 0.85 * p[pPhaserFeedback], mix = p[pPhaserMix];
    double a[2] = {};
    for (int i = 0; i < n; ++i)
    {
        phaserPhase = wrapPhase (phaserPhase + p[pPhaserRate] / fs);
        for (int c = 0; c < 2; ++c)
        {
            if ((i & 7) == 0)
            {
                const double hz = 700.0 * std::pow (2.0, 2.6 * depth * std::sin (kTwoPi * (phaserPhase + 0.25 * c)));
                const double g = std::tan (kPi * std::min (hz, 0.45 * fs) / fs);
                a[c] = (g - 1.0) / (g + 1.0);
            }
            double& x = c == 0 ? l[i] : r[i];
            double v = x + feedback * phaserLast[c];
            for (double& z : phaserState[c])
            {
                const double y = a[c] * v + z;
                z = v - a[c] * y;
                v = y;
            }
            phaserLast[c] = std::abs (v) < 1.0e-20 ? 0.0 : v;
            x += mix * (v - x) * 0.999; // the notches are where the two meet in opposite phase
        }
    }
}

void Effects::flanger (double* l, double* r, int n) noexcept
{
    const double depth = p[pFlangerDepth], feedback = 0.9 * p[pFlangerFeedback], mix = p[pFlangerMix];
    for (int i = 0; i < n; ++i)
    {
        flangerPhase = wrapPhase (flangerPhase + p[pFlangerRate] / fs);
        for (int c = 0; c < 2; ++c)
        {
            double& x = c == 0 ? l[i] : r[i];
            const double sweep = 0.5 + 0.5 * std::sin (kTwoPi * (flangerPhase + 0.25 * c));
            auto& line = flangerLine[c];
            line.write (x + feedback * flangerLast[c]);
            const double y = line.read ((0.0006 + 0.006 * depth * sweep) * fs);
            line.advance();
            flangerLast[c] = std::abs (y) < 1.0e-20 ? 0.0 : y;
            x += mix * (0.7 * (x + y) * (1.0 - 0.35 * feedback) - x);
        }
    }
}

void Effects::tremolo (double* l, double* r, int n) noexcept
{
    const bool pan = p[pTremMode] > 0.5f;
    double rate = p[pTremRate];
    if (p[pTremSync] > 0.5f)
        rate = dsp::beatsToHz (tempo, dsp::syncedBeats ((int) (p[pTremDiv] + 0.5f), 0));
    const double depth = p[pTremDepth], smooth = 1.0 - std::exp (-1.0 / (0.002 * fs));
    for (int i = 0; i < n; ++i)
    {
        tremPhase = wrapPhase (tremPhase + rate / fs);
        const double s = std::sin (kTwoPi * tremPhase);
        for (int c = 0; c < 2; ++c)
        {
            const double wave = pan && c == 1 ? -s : s;
            tremGain[c] += smooth * (1.0 - depth * (0.5 + 0.5 * wave) - tremGain[c]);
        }
        l[i] *= tremGain[0];
        r[i] *= tremGain[1];
    }
}

void Effects::rotary (double* l, double* r, int n) noexcept
{
    const int speed = (int) (p[pRotarySpeed] + 0.5f);
    const double hornTarget = speed == 0 ? 0.8 : speed == 1 ? 6.6 : 0.0;
    const double drumTarget = speed == 0 ? 0.7 : speed == 1 ? 5.7 : 0.0;
    // the light horn gets to speed much sooner than the heavy drum
    const double hornStep = 1.0 - std::exp (-1.0 / (0.6 * fs)), drumStep = 1.0 - std::exp (-1.0 / (2.5 * fs));
    const double balance = p[pRotaryBalance], mix = mixOf (p[pRotaryMix], m.rotaryMix);
    const double drive = 1.0 + 5.0 * p[pRotaryDrive], makeUp = 1.0 / std::sqrt (drive);
    const double cross = 1.0 - std::exp (-kTwoPi * 800.0 / fs);
    for (int i = 0; i < n; ++i)
    {
        hornRate += hornStep * (hornTarget - hornRate);
        drumRate += drumStep * (drumTarget - drumRate);
        hornPhase = wrapPhase (hornPhase + hornRate / fs);
        drumPhase = wrapPhase (drumPhase - drumRate / fs);
        const double in = makeUp * softSat (drive * 0.5 * (l[i] + r[i]));
        rotaryLow[0] += cross * (in - rotaryLow[0]);
        rotaryLow[1] += cross * (rotaryLow[0] - rotaryLow[1]);
        const double low = rotaryLow[1], high = in - low;
        for (int c = 0; c < 2; ++c)
        {
            // two microphones a quarter turn apart
            const double horn = std::sin (kTwoPi * (hornPhase + 0.25 * c)), drum = std::sin (kTwoPi * (drumPhase + 0.25 * c));
            auto& line = rotaryLine[c];
            line.write (high);
            const double moved = line.read ((0.0011 + 0.00045 * horn) * fs);
            line.advance();
            const double y = (0.4 + 1.2 * balance) * moved * (1.0 + 0.45 * horn) + (1.6 - 1.2 * balance) * low * (1.0 + 0.25 * drum);
            double& x = c == 0 ? l[i] : r[i];
            x += mix * (y - x);
        }
    }
}

void Effects::delay (double* l, double* r, int n) noexcept
{
    const double feedback = std::clamp (p[pDelayFeedback] + m.delayFeedback, 0.0, 0.95), mix = mixOf (p[pDelayMix], m.delayMix);
    const bool pingPong = p[pDelayPingPong] > 0.5f;
    const double a = 1.0 - std::exp (-kTwoPi * std::min (0.45 * fs, 18000.0 * std::pow (0.06, (double) p[pDelayDamp])) / fs);
    const double glide = 1.0 - std::exp (-1.0 / (0.08 * fs));
    if (delayTime <= 0.0)
        delayTime = delayTarget;
    for (int i = 0; i < n; ++i)
    {
        delayTime += glide * (delayTarget - delayTime);
        const double d = std::max (1.0, delayTime - 1.0);
        const double echoL = delayLine[0].read (d), echoR = delayLine[1].read (d);
        delayLow[0] += a * (echoL - delayLow[0]);
        delayLow[1] += a * (echoR - delayLow[1]);
        for (double& z : delayLow)
            if (std::abs (z) < 1.0e-20)
                z = 0.0;
        if (pingPong)
        {
            delayLine[0].write (0.5 * (l[i] + r[i]) + feedback * delayLow[1]);
            delayLine[1].write (feedback * delayLow[0]);
        }
        else
        {
            delayLine[0].write (l[i] + feedback * delayLow[0]);
            delayLine[1].write (r[i] + feedback * delayLow[1]);
        }
        delayLine[0].advance();
        delayLine[1].advance();
        l[i] += mix * delayLow[0];
        r[i] += mix * delayLow[1];
    }
}

void Effects::reverb (double* l, double* r, int n) noexcept
{
    const double mix = mixOf (p[pReverbMix], m.reverbMix), pre = std::max (1.0, 0.001 * p[pReverbPre] * fs);
    for (int i = 0; i < n; ++i)
    {
        const double inL = preLine[0].process (l[i], pre), inR = preLine[1].process (r[i], pre);
        double wetL = 0.0, wetR = 0.0;
        fdn.process (inL, inR, wetL, wetR);
        l[i] += mix * (wetL - 0.4 * l[i]);
        r[i] += mix * (wetR - 0.4 * r[i]);
    }
}

void Effects::compressor (double* l, double* r, int n) noexcept
{
    const double threshold = p[pCompThreshold], slope = 1.0 - 1.0 / std::max (1.0f, p[pCompRatio]);
    const double attack = dsp::timeToCoefficient (p[pCompAttack], fs), release = dsp::timeToCoefficient (p[pCompRelease], fs);
    const double makeUp = dsp::dbToGain (p[pCompMakeup]);
    for (int i = 0; i < n; ++i)
    {
        const double peak = std::max (std::abs (l[i]), std::abs (r[i]));
        const double over = std::max (0.0, dsp::gainToDb (peak) - threshold) * slope;
        const double k = over > compEnvelope ? attack : release;
        compEnvelope = dsp::flushTiny (k * compEnvelope + (1.0 - k) * over);
        const double g = makeUp * dsp::dbToGain (-compEnvelope);
        l[i] *= g;
        r[i] *= g;
    }
}

void Effects::width (double* l, double* r, int n) noexcept
{
    const double w = p[pWidthAmount];
    for (int i = 0; i < n; ++i)
    {
        const double mid = 0.5 * (l[i] + r[i]), side = 0.5 * w * (l[i] - r[i]);
        l[i] = mid + side;
        r[i] = mid - side;
    }
}

void Effects::limiter (double* l, double* r, int n) noexcept
{
    if (p[pLimiterOn] <= 0.5f)
    {
        limiterGain = 1.0;
        return;
    }
    const double ceiling = dsp::dbToGain (p[pLimiterCeiling]);
    const double release = std::exp (-1.0 / (0.15 * fs));
    for (int i = 0; i < n; ++i)
    {
        const double peak = std::max (std::abs (l[i]), std::abs (r[i]));
        const double needed = peak > ceiling ? ceiling / peak : 1.0;
        limiterGain = needed < limiterGain ? needed : 1.0 - (1.0 - limiterGain) * release;
        l[i] *= limiterGain;
        r[i] *= limiterGain;
    }
}
} // namespace ofx::synth
