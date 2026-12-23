#include "HeadphonesSpeakerSimDsp.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::headphonesspeakersim
{
namespace
{
    constexpr double kDegToRad = dsp::kPi / 180.0;
    constexpr double kSmoothSeconds = 0.02;
    constexpr double kMinItdSamples = 2.5;
    constexpr double kOutLimit = 32.0;

    // surfaces: left wall, right wall, front wall, back wall, floor, ceiling
    constexpr double kRho[kNumTaps] = { 0.70, 0.70, 0.65, 0.60, 0.50, 0.75 };
    constexpr double kCutoff[kNumTaps] = { 5500.0, 5500.0, 4500.0, 4000.0, 3000.0, 4500.0 };
} // namespace

// ------------------------------------------------------------------------------------ model
double interauralDelaySeconds (double angleDeg, double headCm) noexcept
{
    const double theta = 0.5 * angleDeg * kDegToRad;
    return headCm * 0.01 / kSpeedOfSound * (theta + std::sin (theta));
}

double shadowAlpha (double incidenceDeg) noexcept
{
    return 1.05 + 0.95 * std::cos (incidenceDeg * 1.2 * kDegToRad);
}

ShadowRatio shadowRatio (double sampleRate, double angleDeg, double headCm) noexcept
{
    const double thetaDeg = 0.5 * angleDeg;
    const double alphaNear = shadowAlpha (90.0 - thetaDeg);
    const double alphaFar = shadowAlpha (90.0 + thetaDeg);
    const double p = sampleRate * headCm * 0.01 / kSpeedOfSound; // = 2 fs / (2 w0)
    const double den = 1.0 + alphaNear * p;
    ShadowRatio r;
    r.b0 = (1.0 + alphaFar * p) / den;
    r.b1 = (1.0 - alphaFar * p) / den;
    r.a1 = (1.0 - alphaNear * p) / den;
    return r;
}

void roomReflections (double distance, double angleDeg, Reflection (&out)[kNumTaps]) noexcept
{
    const double theta = 0.5 * angleDeg * kDegToRad;
    const double xs = -distance * std::sin (theta); // left speaker
    const double ys = distance * std::cos (theta);
    const double ix[kNumTaps] = { -2.0 * kRoomHalfWidth - xs, 2.0 * kRoomHalfWidth - xs, xs, xs, xs, xs };
    const double iy[kNumTaps] = { ys, ys, 2.0 * kRoomFront - ys, -2.0 * kRoomBack - ys, ys, ys };
    const double iz[kNumTaps] = { 0.0, 0.0, 0.0, 0.0, -2.0 * kRoomBelow, 2.0 * kRoomAbove };
    for (int k = 0; k < kNumTaps; ++k)
    {
        const double path = std::sqrt (ix[k] * ix[k] + iy[k] * iy[k] + iz[k] * iz[k]);
        const double minDelay = 0.003 + 0.0008 * (double) k; // keeps the six arrivals apart at large distances
        out[k].delaySeconds = std::clamp ((path - distance) / kSpeedOfSound, minDelay, 0.025);
        out[k].gain = kRho[k] * distance / path;
        out[k].lateral = ix[k] / path;
        out[k].cutoffHz = kCutoff[k];
    }
}

double roomEnergyTarget (double room01, double distance) noexcept
{
    return kRoomEnergy * std::clamp (room01, 0.0, 1.0) * distance / (distance + 1.0);
}

// ------------------------------------------------------------------------------------ engine
void HeadphonesSpeakerSimEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    shadowDelay.prepare ((int) std::ceil (fs * 0.0008) + 16);
    shadowDelay.setInterpolation (dsp::FractionalDelay::Interpolation::Allpass);
    for (auto& l : srcLine)
    {
        l.prepare ((int) std::ceil (fs * 0.027) + 16);
        l.setInterpolation (dsp::FractionalDelay::Interpolation::Hermite);
    }
    for (auto& b : lowCut)
        b.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, kRoomLowCutHz, 0.7071067811865476, 0.0));
    for (auto* s : { &sAngle, &sDist, &sHead, &sRoom, &sBass, &sAmount, &sOut, &sMid, &sSide })
        s->reset (fs, kSmoothSeconds);
    reset();
}

void HeadphonesSpeakerSimEngine::setParams (const Params& p) noexcept
{
    target = p;
    sAngle.setTargetValue (std::clamp (p.angleDeg, 20.0, 90.0));
    sDist.setTargetValue (std::clamp (p.distance, 0.5, 4.0));
    sHead.setTargetValue (std::clamp (p.headCm, 7.0, 11.0));
    sRoom.setTargetValue (std::clamp (p.room, 0.0, 1.0));
    sBass.setTargetValue (std::clamp (p.bassDb, -6.0, 6.0));
    sAmount.setTargetValue (std::clamp (p.amount, 0.0, 1.0));
    sOut.setTargetValue (dsp::dbToGain (std::clamp (p.outDb, -48.0, 48.0)));
    sMid.setTargetValue (p.check == 2 ? 0.0 : 1.0);
    sSide.setTargetValue (p.check == 1 ? 0.0 : 1.0);
}

void HeadphonesSpeakerSimEngine::clearStates() noexcept
{
    shadowDelay.reset();
    for (auto& l : srcLine)
        l.reset();
    shZ = 0.0;
    for (auto& a : lpState)
        for (auto& b : a)
            for (auto& v : b)
                v = 0.0;
    for (auto& b : bass)
        b.reset();
    for (auto& b : lowCut)
        b.reset();
}

void HeadphonesSpeakerSimEngine::reset() noexcept
{
    clearStates();
    sAngle.setCurrentAndTargetValue (sAngle.getTargetValue());
    sDist.setCurrentAndTargetValue (sDist.getTargetValue());
    sHead.setCurrentAndTargetValue (sHead.getTargetValue());
    sRoom.setCurrentAndTargetValue (sRoom.getTargetValue());
    sBass.setCurrentAndTargetValue (sBass.getTargetValue());
    sAmount.setCurrentAndTargetValue (sAmount.getTargetValue());
    sOut.setCurrentAndTargetValue (sOut.getTargetValue());
    sMid.setCurrentAndTargetValue (sMid.getTargetValue());
    sSide.setCurrentAndTargetValue (sSide.getTargetValue());
    bassAppliedDb = 1.0e9;
    bassOn = false;
    roomOn = false;
    next = evaluate (sAngle.getCurrentValue(), sDist.getCurrentValue(), sHead.getCurrentValue(), sRoom.getCurrentValue(),
                     sBass.getCurrentValue());
    prev = next;
    applyFrame (next, true);
    tickLeft = 0;
}

HeadphonesSpeakerSimEngine::Frame HeadphonesSpeakerSimEngine::evaluate (double angle, double distance, double head, double room,
                                                    double bassDb) const noexcept
{
    Frame f;
    f.itd = std::max (kMinItdSamples, interauralDelaySeconds (angle, head) * fs);
    f.shadow = shadowRatio (fs, angle, head);
    f.bassDb = bassDb;

    const double energy = roomEnergyTarget (room, distance);
    f.roomOn = energy > 0.0;
    f.level = 1.0 / std::sqrt (1.0 + energy);
    Reflection refl[kNumTaps];
    roomReflections (distance, angle, refl);
    double sumSq = 0.0;
    for (const auto& r : refl)
        sumSq += r.gain * r.gain;
    const double scale = f.roomOn ? std::sqrt (energy / std::max (1.0e-12, sumSq)) : 0.0;
    const double a = head * 0.01;
    for (int k = 0; k < kNumTaps; ++k)
    {
        const double p = refl[k].lateral;
        const double extra = fs * a / kSpeedOfSound * (std::asin (std::min (1.0, std::abs (p))) + std::abs (p));
        for (int e = 0; e < 2; ++e)
        {
            const double pe = e == 0 ? p : -p; // positive: this ear is the far one for this reflection
            const double far = std::max (0.0, pe);
            f.tapDelay[e][k] = refl[k].delaySeconds * fs + extra * far;
            f.tapGain[e][k] = scale * refl[k].gain * (1.0 - 0.3 * std::clamp (pe, -1.0, 1.0));
            const double fc = std::min (0.45 * fs, refl[k].cutoffHz * (1.0 - 0.5 * far));
            f.tapLp[e][k] = 1.0 - std::exp (-dsp::kTwoPi * fc / fs);
        }
    }
    return f;
}

void HeadphonesSpeakerSimEngine::applyFrame (const Frame& f, bool snap) noexcept
{
    if (snap)
    {
        dCur = f.itd;
        dStep = 0.0;
        levelCur = f.level;
        levelStep = 0.0;
        shCur = f.shadow;
        shStep = {};
        for (int e = 0; e < 2; ++e)
            for (int k = 0; k < kNumTaps; ++k)
            {
                tapDelayCur[e][k] = f.tapDelay[e][k];
                tapDelayStep[e][k] = 0.0;
            }
    }
}

void HeadphonesSpeakerSimEngine::tick() noexcept
{
    prev = next;
    const double angle = sAngle.skip (kTick);
    const double dist = sDist.skip (kTick);
    const double head = sHead.skip (kTick);
    const double room = sRoom.skip (kTick);
    const double bassDb = sBass.skip (kTick);
    next = evaluate (angle, dist, head, room, bassDb);

    const double inv = 1.0 / (double) kTick;
    dCur = prev.itd;
    dStep = (next.itd - prev.itd) * inv;
    levelCur = prev.level;
    levelStep = (next.level - prev.level) * inv;
    shCur = prev.shadow;
    shStep.b0 = (next.shadow.b0 - prev.shadow.b0) * inv;
    shStep.b1 = (next.shadow.b1 - prev.shadow.b1) * inv;
    shStep.a1 = (next.shadow.a1 - prev.shadow.a1) * inv;
    for (int e = 0; e < 2; ++e)
        for (int k = 0; k < kNumTaps; ++k)
        {
            tapDelayCur[e][k] = prev.tapDelay[e][k];
            tapDelayStep[e][k] = (next.tapDelay[e][k] - prev.tapDelay[e][k]) * inv;
        }

    if (! next.roomOn && roomOn && ! prev.roomOn)
    {
        for (auto& a : lpState)
            for (auto& b : a)
                for (auto& v : b)
                    v = 0.0;
    }
    roomOn = next.roomOn || prev.roomOn;

    const bool bassMoving = sBass.isSmoothing() || bassDb != 0.0;
    if (bassMoving)
    {
        if (bassDb != bassAppliedDb)
        {
            const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 120.0, 0.7071067811865476, bassDb);
            bass[0].setCoeffs (c);
            bass[1].setCoeffs (c);
            bassAppliedDb = bassDb;
        }
        bassOn = true;
    }
    else if (bassOn)
    {
        bass[0].reset();
        bass[1].reset();
        bassOn = false;
        bassAppliedDb = 1.0e9;
    }
}

void HeadphonesSpeakerSimEngine::process (float* left, float* right, int numSamples) noexcept
{
    bool bad = false;
    for (int i = 0; i < numSamples; ++i)
    {
        if (tickLeft <= 0)
        {
            tick();
            tickLeft = kTick;
        }
        --tickLeft;

        const double l = std::isfinite (left[i]) ? (double) left[i] : 0.0;
        const double r = std::isfinite (right[i]) ? (double) right[i] : 0.0;
        const double gm = sMid.getNextValue(), gs = sSide.getNextValue();
        const double amount = sAmount.getNextValue(), outGain = sOut.getNextValue();

        // check: applied before everything else (Stereo = untouched)
        double mid = 0.5 * (l + r), side = 0.5 * (l - r);
        double xl = l, xr = r;
        if (gm != 1.0 || gs != 1.0)
        {
            mid *= gm;
            side *= gs;
            xl = mid + side;
            xr = mid - side;
        }

        // direct sound: the mid passes, the side goes through (1 - Rr) / (1 + Rr) as y = side - Rr (side + y)
        const double v = shadowDelay.read (dCur);
        const double u = shCur.b0 * v + shZ;
        shZ = shCur.b1 * v - shCur.a1 * u;
        const double y = side - kFarGain * u;
        shadowDelay.write (side + y);
        shadowDelay.advance();
        dCur += dStep;
        shCur.b0 += shStep.b0;
        shCur.b1 += shStep.b1;
        shCur.a1 += shStep.a1;

        double wl = mid + y, wr = mid - y;

        // early reflections of both speakers, rendered to both ears (the right speaker is the mirror image)
        srcLine[0].write (lowCut[0].process (xl));
        srcLine[1].write (lowCut[1].process (xr));
        if (roomOn)
        {
            double ear[2];
            for (int e = 0; e < 2; ++e)
            {
                double sum[2];
                for (int s = 0; s < 2; ++s)
                {
                    const int pe = e ^ s;
                    double acc = 0.0;
                    for (int k = 0; k < kNumTaps; ++k)
                    {
                        double& st = lpState[s][e][k];
                        st += next.tapLp[pe][k] * (srcLine[s].read (tapDelayCur[pe][k]) - st);
                        acc += next.tapGain[pe][k] * st;
                    }
                    sum[s] = acc;
                }
                ear[e] = sum[0] + sum[1];
            }
            wl = (wl + ear[0]) * levelCur;
            wr = (wr + ear[1]) * levelCur;
        }
        levelCur += levelStep;
        srcLine[0].advance();
        srcLine[1].advance();
        for (int e = 0; e < 2; ++e)
            for (int k = 0; k < kNumTaps; ++k)
                tapDelayCur[e][k] += tapDelayStep[e][k];

        if (bassOn)
        {
            wl = bass[0].process (wl);
            wr = bass[1].process (wr);
        }

        if (! std::isfinite (wl) || ! std::isfinite (wr))
        {
            bad = true;
            left[i] = right[i] = 0.0f;
            continue;
        }

        const double ol = (xl + amount * (wl - xl)) * outGain;
        const double orr = (xr + amount * (wr - xr)) * outGain;
        left[i] = (float) std::clamp (ol, -kOutLimit, kOutLimit);
        right[i] = (float) std::clamp (orr, -kOutLimit, kOutLimit);
    }
    if (bad)
    {
        clearStates();
        bassAppliedDb = 1.0e9;
        tickLeft = 0;
    }
}
} // namespace ofx::headphonesspeakersim
