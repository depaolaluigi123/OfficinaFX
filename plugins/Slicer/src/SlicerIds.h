// Parameter ids. Stable: they are stored in sessions.
#pragma once

#include <juce_core/juce_core.h>

namespace ofx::slicer
{
inline constexpr int kSteps = 32, kPatterns = 16, kCustom = kPatterns;

namespace ids
{
    inline constexpr const char* pattern = "pattern";
    inline constexpr const char* length = "steps";
    inline constexpr const char* sync = "sync";
    inline constexpr const char* rate = "rate";
    inline constexpr const char* swing = "swing";
    inline constexpr const char* gate = "gate";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* depth = "depth";
    inline constexpr const char* panOn = "panOn";
    inline constexpr const char* filterOn = "filterOn";
    inline constexpr const char* resonance = "resonance";
    inline constexpr const char* accent = "accent";
    inline constexpr const char* retrigger = "retrigger";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* output = "output";

    // per step: "level1" .. "level32" and so on
    inline juce::String step (const char* lane, int i) { return juce::String (lane) + juce::String (i + 1); }
    inline constexpr const char* level = "level";
    inline constexpr const char* tie = "tie";
    inline constexpr const char* chance = "chance";
    inline constexpr const char* pan = "pan";
    inline constexpr const char* filter = "filter";
    inline constexpr const char* mark = "accentStep";
} // namespace ids

enum Retrigger { kByHost = 0, kByInput };
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::slicer
