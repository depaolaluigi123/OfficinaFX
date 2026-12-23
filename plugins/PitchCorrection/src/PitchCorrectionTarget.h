// OfficinaFX - Automatic Pitch Corrector: octave tracking, note choice and correction amount (no JUCE). GPLv3.
#pragma once

#include "PitchCorrectionEngine.h"
#include "PitchCorrectionIds.h"

#include <ofx/dsp/PitchDetector.h>

#include <algorithm>
#include <cmath>

namespace ofx::pitchcorrection
{
/** Absolute pitch classes (0 = C) that are allowed targets. */
struct NoteSet
{
    bool allowed[12] = {};
    bool any() const noexcept
    {
        for (bool b : allowed)
            if (b)
                return true;
        return false;
    }
};

inline NoteSet makeNoteSet (int key, int scale, const bool* custom) noexcept
{
    static const int kIntervals[kNumScales][12] = {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, // chromatic
        { 0, 2, 4, 5, 7, 9, 11, -1 },             // major
        { 0, 2, 3, 5, 7, 8, 10, -1 },             // natural minor
        { 0, 2, 3, 5, 7, 8, 11, -1 },             // harmonic minor
        { 0, 2, 3, 5, 7, 9, 11, -1 },             // melodic minor
        { 0, 2, 4, 7, 9, -1 },                    // major pentatonic
        { 0, 3, 5, 7, 10, -1 },                   // minor pentatonic
        { 0, 3, 5, 6, 7, 10, -1 },                // blues
        { -1 }
    };
    NoteSet s;
    if (scale == kCustom)
    {
        for (int i = 0; i < 12; ++i)
            s.allowed[i] = custom[i];
        return s;
    }
    const int* iv = kIntervals[std::clamp (scale, 0, (int) kNumScales - 1)];
    for (int i = 0; i < 12 && iv[i] >= 0; ++i)
        s.allowed[((key + iv[i]) % 12 + 12) % 12] = true;
    return s;
}

struct LogicParams
{
    NoteSet notes;
    double speedMs = 40.0, amount = 1.0, humanize = 0.0, vibrato = 1.0;
    double transposeSemis = 0.0, reference = 440.0;
    bool midi = false;
    int midiNote = -1;
    double minHz = 100.0, maxHz = 700.0;
};

/** Result of one analysis frame. */
struct LogicOut
{
    ControlFrame control;
    double detectedMidi = -1.0;  ///< < 0: nothing
    double correctedMidi = -1.0; ///< pitch of the output (transposition included)
    int targetNote = -1;
};

class PitchCorrectionLogic
{
public:
    void prepare (double frameSeconds) noexcept
    {
        dt = frameSeconds;
        // 4th order Butterworth low-pass at 3 Hz (two biquads) on the pitch, sampled once per frame
        const double fsF = 1.0 / dt, fc = 3.0;
        const double k = std::tan (3.14159265358979323846 * fc / fsF);
        const double qs[2] = { 0.5411961, 1.3065630 };
        for (int s = 0; s < 2; ++s)
        {
            const double norm = 1.0 / (1.0 + k / qs[s] + k * k);
            lp[s].b0 = k * k * norm;
            lp[s].b1 = 2.0 * lp[s].b0;
            lp[s].b2 = lp[s].b0;
            lp[s].a1 = 2.0 * (k * k - 1.0) * norm;
            lp[s].a2 = (1.0 - k / qs[s] + k * k) * norm;
        }
        reset();
    }

    void reset() noexcept
    {
        histCount = 0;
        voicedRun = unvoicedRun = 0;
        isActive = false;
        curNote = -1;
        trSmooth = 0.0;
        lastHz = 0.0;
    }

    LogicOut update (const ofx::dsp::PitchDetector::Result& r, double frameTime, const LogicParams& P) noexcept
    {
        LogicOut out;
        out.control.time = frameTime;
        double hz = 0.0;
        if (r.voiced && r.hz > 0.0)
        {
            hz = octaveFix (r.hz, r.clarity, P.minHz, P.maxHz);
            ++voicedRun;
            unvoicedRun = 0;
            lastHz = hz;
        }
        else
        {
            histCount = 0;
            ++unvoicedRun;
            voicedRun = 0;
        }
        bool voiced = hz > 0.0;
        if (! isActive && voicedRun >= 3)
            beginNote();
        if (isActive && unvoicedRun >= 3)
            isActive = false;
        if (isActive && ! voiced && lastHz > 0.0)
        {
            hz = lastHz; // short gap: hold
            voiced = true;
        }
        out.control.voiced = voiced;
        out.control.hz = voiced ? hz : 0.0;

        if (! isActive || ! voiced)
        {
            trSmooth = P.transposeSemis;
            out.control.active = false;
            return out;
        }
        // transposition glides (about 20 ms) while a note sounds
        trSmooth += (P.transposeSemis - trSmooth) * (1.0 - std::exp (-dt / 0.02));
        if (std::abs (P.transposeSemis - trSmooth) < 1.0e-6)
            trSmooth = P.transposeSemis;

        const double p = 69.0 + 12.0 * std::log2 (hz / P.reference);
        int target = -1;
        if (P.midi)
            target = P.midiNote;
        else if (P.notes.any())
            target = chooseNote (p, P.notes);
        if (target != curNote || fresh)
        {
            noteChanged (p);
            curNote = target;
        }
        noteAge += dt;

        double shift = 0.0; // semitones, without the transposition
        if (curNote >= 0)
        {
            const double tgt = (double) curNote;
            const double humTime = std::clamp ((noteAge - 0.25) / 0.5, 0.0, 1.0);
            const double c = centre (p);
            const double dev = std::abs (tgt - c);
            const double smallDev = std::clamp ((0.35 - dev) / 0.10, 0.0, 1.0); // 1 below 25 cents, 0 above 35
            const double amt = P.amount * (1.0 - 0.3 * P.humanize * humTime * smallDev);
            if (P.speedMs <= 0.0)
            {
                yc = tgt;
                shift = amt * (tgt - p);
            }
            else
            {
                const double tau = P.speedMs * 0.001 / 3.0 * (1.0 + 3.0 * P.humanize * humTime);
                yc += (tgt - yc) * (1.0 - std::exp (-dt / tau));
                shift = amt * (yc - c) - (1.0 - P.vibrato) * (p - c);
            }
        }
        const double total = shift + trSmooth;
        out.control.active = true;
        out.control.ratio = std::clamp (std::pow (2.0, total / 12.0), PsolaEngine::kMinRatio, PsolaEngine::kMaxRatio);
        out.detectedMidi = p;
        out.correctedMidi = p + total;
        out.targetNote = curNote;
        return out;
    }

private:
    struct Bq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    void beginNote() noexcept
    {
        isActive = true;
        curNote = -1;
        noteAge = 0.0;
        fresh = true;
    }

    void noteChanged (double p) noexcept
    {
        base = p;
        lp[0].z1 = lp[0].z2 = lp[1].z1 = lp[1].z2 = 0.0;
        if (fresh)
        {
            yc = p;
            fresh = false;
        }
        noteAge = 0.0;
        cCurrent = p;
    }

    double centre (double p) noexcept
    {
        double v = p - base;
        v = lp[0].process (v);
        v = lp[1].process (v);
        cCurrent = base + v;
        return cCurrent;
    }

    int chooseNote (double p, const NoteSet& s) noexcept
    {
        auto allowedNote = [&] (int n) { return s.allowed[((n % 12) + 12) % 12]; };
        const int nearest = (int) std::lround (p);
        auto findNearest = [&]
        {
            int best = -1;
            double bd = 1.0e9;
            for (int n = nearest - 12; n <= nearest + 12; ++n)
                if (allowedNote (n) && std::abs ((double) n - p) < bd)
                    bd = std::abs ((double) n - p), best = n;
            return best;
        };
        if (curNote < 0 || ! allowedNote (curNote))
            return findNearest();
        if (noteAge < 0.030)
            return curNote;
        int up = curNote + 1, down = curNote - 1;
        while (up < curNote + 12 && ! allowedNote (up))
            ++up;
        while (down > curNote - 12 && ! allowedNote (down))
            --down;
        const double gu = up - curNote, gd = curNote - down;
        const double lu = std::min (0.6 * gu, 0.5 * gu + 0.35), ld = std::min (0.6 * gd, 0.5 * gd + 0.35);
        if (p > curNote + lu || p < curNote - ld)
            return findNearest();
        return curNote;
    }

    /** Small lowest-cost path over the last frames: every frame may be taken as it is or an octave up or down. */
    double octaveFix (double hz, double clarity, double minHz, double maxHz) noexcept
    {
        if (histCount == kHist)
        {
            for (int i = 1; i < kHist; ++i)
                histHz[i - 1] = histHz[i], histClar[i - 1] = histClar[i];
            --histCount;
        }
        histHz[histCount] = hz;
        histClar[histCount] = clarity;
        ++histCount;
        const int n = histCount;
        double cost[kHist][3];
        int back[kHist][3];
        auto freq = [&] (int i, int k) { return histHz[i] * (k == 0 ? 1.0 : k == 1 ? 2.0 : 0.5); };
        auto own = [&] (int i, int k)
        {
            if (k == 0)
                return 0.0;
            double c = 2.5 * histClar[i];
            const double f = freq (i, k);
            if (f < minHz * 0.9 || f > maxHz * 1.1)
                c += 50.0;
            return c;
        };
        for (int k = 0; k < 3; ++k)
            cost[0][k] = own (0, k), back[0][k] = 0;
        for (int i = 1; i < n; ++i)
            for (int k = 0; k < 3; ++k)
            {
                double best = 1.0e18;
                int bj = 0;
                for (int j = 0; j < 3; ++j)
                {
                    const double jump = std::abs (12.0 * std::log2 (freq (i, k) / freq (i - 1, j)));
                    const double tc = jump <= 5.0 ? 0.05 * jump : 1.0 + 0.5 * (jump - 5.0);
                    const double c = cost[i - 1][j] + tc;
                    if (c < best)
                        best = c, bj = j;
                }
                cost[i][k] = best + own (i, k);
                back[i][k] = bj;
            }
        int bk = 0;
        for (int k = 1; k < 3; ++k)
            if (cost[n - 1][k] < cost[n - 1][bk] - 1.0e-12)
                bk = k;
        // keep the corrected values in the history so that the path stays consistent
        int k = bk;
        for (int i = n - 1; i >= 0; --i)
        {
            const int kk = k;
            k = back[i][kk];
            histHz[i] = freq (i, kk);
        }
        return histHz[n - 1];
    }

    static constexpr int kHist = 6;
    double dt = 0.005;
    Bq lp[2];
    double histHz[kHist] = {}, histClar[kHist] = {};
    int histCount = 0, voicedRun = 0, unvoicedRun = 0;
    bool isActive = false, fresh = false;
    int curNote = -1;
    double noteAge = 0.0, base = 0.0, yc = 0.0, trSmooth = 0.0, lastHz = 0.0, cCurrent = 0.0;
};
} // namespace ofx::pitchcorrection
