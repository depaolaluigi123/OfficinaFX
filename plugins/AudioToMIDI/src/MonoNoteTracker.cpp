#include "MonoNoteTracker.h"

#include <algorithm>
#include <cmath>

namespace ofx::a2m
{
void MonoNoteTracker::prepare (double sampleRate, bool bass)
{
    fs = sampleRate;
    dsp::PitchDetector::Config c;
    c.minHz = bass ? 29.0 : 68.0;
    c.maxHz = bass ? 500.0 : 1400.0;
    c.hopSeconds = 0.005;
    c.periodsInWindow = bass ? 2.4 : 2.8;
    c.internalRate = 11025.0;
    detector.prepare (fs, c);
    blockLen = std::max (8, (int) std::lround (0.002 * fs));
    reset();
}

void MonoNoteTracker::reset() noexcept
{
    detector.reset();
    count = 0;
    blockFill = 0;
    blockEnergy = blockPower = previous = 0.0;
    past.fill (0.0);
    power.fill (0.0);
    pastPos = 0;
    attack = attackUsed = -1;
    attackPeak = 0.0f;
    note = candidate = -1;
    candidateCount = 0;
    hz = level = peak = offset = lastPitch = 0.0f;
    noteStart = changeAt = 0;
    lowSince = -1;
    qRead = qWrite = 0;
}

bool MonoNoteTracker::popEvent (NoteEvent& e) noexcept
{
    if (qRead == qWrite)
        return false;
    e = queue[(size_t) qRead];
    qRead = (qRead + 1) % (int) queue.size();
    return true;
}

void MonoNoteTracker::start (int midi, std::int64_t at, float cents) noexcept
{
    note = midi;
    noteStart = at;
    lowSince = -1;
    peak = level;
    offset = cents / 100.0f;
    const float velocity = std::clamp ((20.0f * std::log10 (std::max (attackPeak, level) + 1.0e-6f) + 46.0f) / 42.0f, 0.02f, 1.0f);
    queue[(size_t) qWrite] = { true, midi, velocity, cents, at };
    qWrite = (qWrite + 1) % (int) queue.size();
}

void MonoNoteTracker::stop (std::int64_t at) noexcept
{
    queue[(size_t) qWrite] = { false, note, 0.0f, 0.0f, std::max (at, noteStart + 1) };
    qWrite = (qWrite + 1) % (int) queue.size();
    note = -1;
    lowSince = -1;
}

bool MonoNoteTracker::push (float x) noexcept
{
    ++count;
    const double v = std::isfinite (x) ? std::clamp ((double) x, -16.0, 16.0) : 0.0;
    const double d = v - previous;
    previous = v;
    blockEnergy += d * d;
    blockPower += v * v;
    if (++blockFill >= blockLen)
    {
        const double e = blockEnergy / blockLen, p = blockPower / blockLen;
        double meanE = 0.0, meanP = 0.0;
        for (int i = 0; i < 16; ++i)
        {
            meanE += past[(size_t) i] / 16.0;
            meanP += power[(size_t) i] / 16.0;
        }
        const double gate = std::pow (10.0, settings.gateDb / 10.0);
        // an attack: the treble (or the whole signal) jumps well above the last 30 ms
        const double jump = 6.0 - 4.0 * settings.retrigger;
        if (p > gate && (e > jump * meanE + 1.0e-10 || p > jump * meanP) && (attack < 0 || count - attack > (std::int64_t) (0.04 * fs)))
        {
            attack = count - blockLen;
            attackPeak = 0.0f;
        }
        if (attack >= 0 && count - attack < (std::int64_t) (0.04 * fs))
            attackPeak = std::max (attackPeak, (float) std::sqrt (2.0 * p));
        past[(size_t) pastPos] = e;
        power[(size_t) pastPos] = p;
        pastPos = (pastPos + 1) % 16;
        blockFill = 0;
        blockEnergy = blockPower = 0.0;
    }
    if (! detector.push (v))
        return false;
    measure();
    return true;
}

void MonoNoteTracker::measure() noexcept
{
    const auto& r = detector.get();
    const auto window = (std::int64_t) (detector.getAnalysisDelaySeconds() * fs);
    const auto wait = (std::int64_t) (settings.wait * fs);
    level = (float) (r.rms * 1.414);
    const float gate = (float) std::pow (10.0, settings.gateDb / 20.0);
    // sensitivity moves the clarity asked of a new note
    const double clarity = 0.93 - 0.2 * settings.sensitivity;

    if (note >= 0)
    {
        peak = std::max (peak, level);
        const bool low = level < gate || level < peak * (float) std::pow (10.0, -settings.releaseDb / 20.0)
                         || r.hz <= 0.0 || r.clarity < 0.55;
        if (! low)
            lowSince = -1;
        else if (lowSince < 0)
            lowSince = count;
        else if (count - lowSince > (std::int64_t) (0.035 * fs))
        {
            stop (lowSince);
            candidate = -1;
        }
    }

    if (r.hz <= 0.0 || r.clarity < clarity || level < gate)
    {
        candidateCount = 0;
        return;
    }
    const float pitch = (float) (69.0 + 12.0 * std::log2 (r.hz / settings.a4));
    const int nearest = (int) std::lround (pitch);
    const bool steady = std::abs (pitch - lastPitch) < 0.35f;
    if (std::abs (pitch - lastPitch) > 0.6f)
        changeAt = count - window;
    lastPitch = pitch;

    const bool fresh = attack >= 0 && attack != attackUsed;
    if (nearest < settings.low || nearest > settings.high)
        return;

    if (nearest == candidate && steady)
        ++candidateCount;
    else
    {
        candidate = nearest;
        candidateCount = 1;
    }

    if (note >= 0)
    {
        const float away = pitch - (float) note;
        const bool bending = settings.bend && std::abs (away) <= (float) settings.bendRange + 0.35f;
        if (std::abs (away) < 0.6f || bending)
        {
            hz = (float) r.hz;
            offset = away;
        }
        // the same or another note plucked again
        if (fresh && count - attack >= wait && candidateCount >= 2)
        {
            const auto at = attack;
            attackUsed = attack;
            stop (at);
            hz = (float) r.hz;
            start (nearest, at, 100.0f * (pitch - (float) nearest));
            return;
        }
        // hammer-on, pull-off, slide: another note without an attack
        if (nearest != note && ! fresh)
        {
            const bool octave = std::abs (nearest - note) % 12 == 0;
            const bool jumped = changeAt > noteStart && count - changeAt < window + (std::int64_t) (0.08 * fs);
            const int needed = octave ? 9 : 4;
            if (candidateCount >= needed && (bending ? jumped && std::abs (away) > 0.8f : std::abs (away) > 0.65f))
            {
                const auto at = jumped ? changeAt + window / 2 : count - window / 2;
                stop (at);
                hz = (float) r.hz;
                start (nearest, at, 100.0f * (pitch - (float) nearest));
            }
        }
        return;
    }

    if (candidateCount >= 3 && (! fresh || count - attack >= wait))
    {
        // hang the note on the attack if there is a recent one, else where the window saw it come
        std::int64_t at = count - window;
        if (attack >= 0 && count - attack < wait + (std::int64_t) (0.12 * fs))
        {
            at = attack;
            attackUsed = attack;
        }
        hz = (float) r.hz;
        start (nearest, at, 100.0f * (pitch - (float) nearest));
    }
}
} // namespace ofx::a2m
