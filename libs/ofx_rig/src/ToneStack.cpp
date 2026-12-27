// OfficinaFX - three band tone control. GPLv3.
#include <ofx/rig/ToneStack.h>

#include <ofx/rig/KnobLaws.h>

#include <algorithm>
#include <cmath>

namespace ofx::rig
{
namespace
{
constexpr int kControlBlock = 16;
constexpr double kShelfSlopeQ = 0.585; // shelf slope 0.7 as the equivalent Q of the cookbook formula
}

void ToneStack::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    step = 40.0 * kControlBlock / (0.03 * fs); // the whole range in 30 ms
    reset();
}

void ToneStack::reset() noexcept
{
    std::copy (targetDb, targetDb + 3, currentDb);
    for (auto& channel : filters)
        for (auto& f : channel)
            f.reset();
    flushSamples = 0;
    active = ! isFlat();
    updateCoefficients();
}

void ToneStack::setKnobs (float bass, float mid, float treble) noexcept
{
    targetDb[0] = bipolarDb (bass);
    targetDb[1] = bipolarDb (mid);
    targetDb[2] = bipolarDb (treble);
}

bool ToneStack::isFlat() const noexcept
{
    for (int b = 0; b < 3; ++b)
        if (targetDb[b] != 0.0 || currentDb[b] != 0.0)
            return false;
    return true;
}

void ToneStack::updateCoefficients() noexcept
{
    const dsp::BiquadCoeffs c[3] = {
        dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 130.0, kShelfSlopeQ, currentDb[0]),
        dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, 650.0, 0.6, currentDb[1]),
        dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 2800.0, kShelfSlopeQ, currentDb[2])
    };
    for (auto& channel : filters)
        for (int b = 0; b < 3; ++b)
            channel[b].setCoeffs (c[b]);
}

void ToneStack::process (float* left, float* right, int numSamples) noexcept
{
    if (! active)
    {
        if (isFlat())
            return;
        active = true;
    }

    float* data[2] = { left, right };

    for (int start = 0; start < numSamples; start += kControlBlock)
    {
        const int n = std::min (kControlBlock, numSamples - start);
        bool moved = false;
        for (int b = 0; b < 3; ++b)
            if (currentDb[b] != targetDb[b])
            {
                currentDb[b] += std::clamp (targetDb[b] - currentDb[b], -step, step);
                moved = true;
            }
        if (moved)
            updateCoefficients();

        for (int ch = 0; ch < 2; ++ch)
        {
            if (data[ch] == nullptr)
                continue;
            for (int i = start; i < start + n; ++i)
            {
                double x = data[ch][i];
                for (auto& f : filters[ch])
                    x = f.process (x);
                if (! std::isfinite (x))
                {
                    for (auto& f : filters[ch])
                        f.reset();
                    x = 0.0;
                }
                data[ch][i] = (float) x;
            }
        }

        // back to flat: let the filter states die out before switching the filters off
        if (isFlat())
        {
            flushSamples += n;
            if (flushSamples > (int) (0.05 * fs))
            {
                reset();
                return;
            }
        }
        else
            flushSamples = 0;
    }
}
} // namespace ofx::rig
