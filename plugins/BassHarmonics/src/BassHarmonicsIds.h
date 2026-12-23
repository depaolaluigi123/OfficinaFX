// Parameter ids (stored in sessions: never rename).
#pragma once

namespace ofx::bassharmonics::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* frequency = "frequency";
inline constexpr const char* harmonics = "harmonics";
inline constexpr const char* harmonicsDecay = "harmonicsDecay";
inline constexpr const char* origBass = "origBass";
inline constexpr const char* subAmount = "subAmount";
inline constexpr const char* subRange = "subRange";
inline constexpr const char* subAlign = "subAlign";
inline constexpr const char* direct = "direct";
inline constexpr const char* response = "response";
inline constexpr const char* highpass = "highpass";
inline constexpr const char* monitor = "monitor";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::bassharmonics::ids

namespace ofx::bassharmonics
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::bassharmonics
