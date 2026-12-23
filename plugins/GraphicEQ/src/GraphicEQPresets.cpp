#include "GraphicEQPresets.h"

#include "GraphicEQIds.h"

#include <cmath>
#include <functional>

namespace ofx::graphiceq
{
namespace
{
    using Values = std::vector<std::pair<juce::String, float>>;

    /** Fills one set of the 30 third-octave bands with shape(centreHz) (dB). */
    void shape (Values& v, int set, const std::function<double (double)>& fn)
    {
        for (int b = 0; b < 30; ++b)
        {
            const double g = fn (kCentres[b]);
            if (std::abs (g) >= 0.05)
                v.push_back ({ ids::band (b, set), (float) std::round (g * 10.0) / 10.0f });
        }
    }

    /** Preset with `count` bands at their default frequencies and the given gains (dB). */
    Values layout (int count, std::initializer_list<float> gains)
    {
        Values v;
        for (int i = 0; i < kNumCounts; ++i)
            if (kCounts[i] == count)
                v.push_back ({ ids::bands, (float) i });
        int b = 0;
        for (float g : gains)
            v.push_back ({ ids::band (b++, 0), g });
        return v;
    }

    /** Smooth bump of height `db` centred at `fc` (Hz), `width` octaves wide (gaussian). */
    double bump (double f, double fc, double width, double db)
    {
        const double o = std::log2 (f / fc) / width;
        return db * std::exp (-o * o);
    }
} // namespace

std::vector<core::FactoryPreset> makeFactoryPresets()
{
    std::vector<core::FactoryPreset> presets;
    presets.push_back ({ "Default", {} });

    {
        Values v;
        shape (v, 0, [] (double f) { return bump (f, 60.0, 1.2, 5.0) + bump (f, 12000.0, 1.2, 5.0) - bump (f, 1000.0, 1.5, 2.0); });
        presets.push_back ({ "Smile", v });
    }
    {
        Values v;
        shape (v, 0, [] (double f) { return -bump (f, 250.0, 0.8, 3.0) + bump (f, 3200.0, 0.9, 4.0) + bump (f, 10000.0, 1.0, 2.5); });
        v.push_back ({ ids::hpf, 80.0f });
        presets.push_back ({ "Vocal Presence", v });
    }
    {
        Values v;
        shape (v, 0, [] (double f) { return bump (f, 70.0, 0.9, 7.0) - bump (f, 400.0, 0.8, 2.0); });
        presets.push_back ({ "Bass Boost", v });
    }
    {
        Values v;
        shape (v, 0, [] (double f) { return bump (f, 16000.0, 0.9, 7.0) + bump (f, 6000.0, 1.0, 1.5); });
        v.push_back ({ ids::qMode, (float) kProportionalQ });
        presets.push_back ({ "Air", v });
    }
    {
        Values v;
        shape (v, 0, [] (double f) { return bump (f, 800.0, 1.0, 6.0) - bump (f, 120.0, 0.8, 2.0); });
        v.push_back ({ ids::hpf, 300.0f });
        v.push_back ({ ids::lpf, 3400.0f });
        presets.push_back ({ "Telephone", v });
    }
    {
        Values v;
        v.push_back ({ ids::linkMode, (float) kMidSide });
        shape (v, 1, [] (double f) { return bump (f, 9000.0, 1.3, 5.0) + bump (f, 500.0, 1.0, 1.5); });
        shape (v, 0, [] (double f) { return bump (f, 90.0, 1.0, 2.0); });
        presets.push_back ({ "Wide Sides", v });
    }
    {
        Values v;
        v.push_back ({ ids::range, 1.0f });
        shape (v, 0, [] (double f) { return 4.0 - 8.0 * std::log2 (f / 25.0) / std::log2 (20000.0 / 25.0); });
        presets.push_back ({ "Tilt Warm", v });
    }
    presets.push_back ({ "4 Bands Warm Tone", layout (4, { 3.0f, -1.5f, 0.0f, 2.0f }) });
    presets.push_back ({ "6 Bands Loudness", layout (6, { 5.0f, 2.0f, -1.5f, -1.0f, 2.0f, 4.0f }) });
    presets.push_back ({ "10 Bands Clear Mix",
                         layout (10, { 1.0f, 2.0f, 0.5f, -2.0f, -1.5f, 0.0f, 1.0f, 2.0f, 1.5f, 2.5f }) });
    return presets;
}
} // namespace ofx::graphiceq
