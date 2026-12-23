// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::clickreducer::ids
{
inline constexpr const char* master = "master";
inline constexpr const char* popOn = "dePopOn";
inline constexpr const char* popThr = "dePopThreshold";
inline constexpr const char* popSens = "dePopSensitivity";
inline constexpr const char* clickOn = "deClickOn";
inline constexpr const char* clickThr = "deClickThreshold";
inline constexpr const char* clickSens = "deClickSensitivity";
inline constexpr const char* crackleOn = "deCrackleOn";
inline constexpr const char* crackleThr = "deCrackleThreshold";
inline constexpr const char* crackleSens = "deCrackleSensitivity";
inline constexpr const char* shape = "shape";
inline constexpr const char* reduction = "reduction";
inline constexpr const char* dialogue = "dialogueMode";
inline constexpr const char* voiceThr = "voiceThreshold";
inline constexpr const char* lowFreq = "lowFreq";
inline constexpr const char* highFreq = "highFreq";
inline constexpr const char* monitor = "monitor";
inline constexpr const char* popDouble = "dePopDouble";
inline constexpr const char* clickDouble = "deClickDouble";
inline constexpr const char* crackleDouble = "deCrackleDouble";
} // namespace ofx::clickreducer::ids

namespace ofx::clickreducer
{
enum MeterSlot
{
    kMeterOut = 0,
    kMeterRemoved
};
} // namespace ofx::clickreducer
