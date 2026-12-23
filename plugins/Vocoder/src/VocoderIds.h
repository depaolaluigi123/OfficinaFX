// Parameter ids. Stable: never rename after release (stored in sessions).
#pragma once

#include <array>
#include <string>

namespace ofx::vocoder
{
inline constexpr int kMaxBands = 40;
inline constexpr int kFixedVoices = 8;
inline constexpr int kEqBands = 5;

namespace ids
{
    inline constexpr const char* bands = "bands";
    inline constexpr const char* formantShift = "formantShift";
    inline constexpr const char* smoothing = "smoothing";
    inline constexpr const char* release = "release";
    inline constexpr const char* spread = "spread";
    inline constexpr const char* synthWave = "synthWave";
    inline constexpr const char* tune = "tune";
    inline constexpr const char* detune = "detune";
    inline constexpr const char* pulseWidth = "pulseWidth";
    inline constexpr const char* synthLevel = "synthLevel";
    inline constexpr const char* scLevel = "scLevel";
    inline constexpr const char* noiseMix = "noiseMix";
    inline constexpr const char* noiseFilter = "noiseFilter";
    inline constexpr const char* carrierMix = "carrierMix";
    inline constexpr const char* modulatorMix = "modulatorMix";
    inline constexpr const char* vocoderMix = "vocoderMix";
    inline constexpr const char* muteMod = "muteMod";
    inline constexpr const char* soloMod = "soloMod";
    inline constexpr const char* muteCar = "muteCar";
    inline constexpr const char* soloCar = "soloCar";
    inline constexpr const char* muteVoc = "muteVoc";
    inline constexpr const char* soloVoc = "soloVoc";
    inline constexpr const char* sustain = "sustain";
    inline constexpr const char* outGain = "outGain";

    /** Indexed ids with stable storage (k is 1-based): group 0 voicePitch1..8, 1 eqGain1..5, 2 eqFreq1..5, 3 eqQ1..5. */
    inline const char* indexed (int group, int k)
    {
        static const auto table = [] {
            std::array<std::array<std::string, 8>, 4> t;
            const char* names[4] = { "voicePitch", "eqGain", "eqFreq", "eqQ" };
            for (int b = 0; b < 4; ++b)
                for (int i = 0; i < 8; ++i)
                    t[(size_t) b][(size_t) i] = std::string (names[b]) + std::to_string (i + 1);
            return t;
        }();
        return table[(size_t) group][(size_t) k - 1].c_str();
    }
    inline const char* voicePitch (int k) { return indexed (0, k); }
    inline const char* eqGain (int k) { return indexed (1, k); }
    inline const char* eqFreq (int k) { return indexed (2, k); }
    inline const char* eqQ (int k) { return indexed (3, k); }
} // namespace ids

enum MeterSlot { kMeterOutL = 0, kMeterOutR };
enum Wave { kSaw = 0, kSquare, kPulse, kDetunedSaw };
} // namespace ofx::vocoder
