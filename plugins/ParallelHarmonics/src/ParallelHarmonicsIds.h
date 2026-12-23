// Parameter ids (stored in sessions: never rename).
#pragma once

namespace ofx::parallelharmonics::ids
{
// [band][type, freq, gain, q]
inline constexpr const char* edgeBand[4][4] = {
    { "edgeB1Type", "edgeB1Freq", "edgeB1Gain", "edgeB1Q" }, { "edgeB2Type", "edgeB2Freq", "edgeB2Gain", "edgeB2Q" },
    { "edgeB3Type", "edgeB3Freq", "edgeB3Gain", "edgeB3Q" }, { "edgeB4Type", "edgeB4Freq", "edgeB4Gain", "edgeB4Q" } };
inline constexpr const char* bodyBand[4][4] = {
    { "bodyB1Type", "bodyB1Freq", "bodyB1Gain", "bodyB1Q" }, { "bodyB2Type", "bodyB2Freq", "bodyB2Gain", "bodyB2Q" },
    { "bodyB3Type", "bodyB3Freq", "bodyB3Gain", "bodyB3Q" }, { "bodyB4Type", "bodyB4Freq", "bodyB4Gain", "bodyB4Q" } };
inline constexpr const char* edgeSend = "edgeSend";
inline constexpr const char* edgeReturn = "edgeReturn";
inline constexpr const char* bodySend = "bodySend";
inline constexpr const char* bodyReturn = "bodyReturn";
inline constexpr const char* harmonicsMode = "harmonicsMode";
inline constexpr const char* tapeSpeed = "tapeSpeed";
inline constexpr const char* tapeDepth = "tapeDepth";
inline constexpr const char* eqBypass = "eqBypass";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::parallelharmonics::ids

namespace ofx::parallelharmonics
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::parallelharmonics
