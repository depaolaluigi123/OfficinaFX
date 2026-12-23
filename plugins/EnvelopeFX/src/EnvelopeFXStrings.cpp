#include "EnvelopeFXStrings.h"

#include "EnvelopeFXCommon.h"

namespace ofx::envelopefx
{
namespace
{
    const StringEntry kStrings[] = {
        { "panel.shape", "Envelope", "Inviluppo" },
        { "panel.detector", "Detector", "Rilevatore" },
        { "panel.sweeps", "Sweeps", "Sweep" },
        { "panel.delay", "Delay", "Delay" },
        { "k.envLength", "Length", "Durata" },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.volumeRange", "Volume", "Volume" },
        { "k.lowCutRange", "Low cut", "Taglio bassi" },
        { "k.lowCutRes", "Low res", "Ris. bassi" },
        { "k.highCutRange", "High cut", "Taglio alti" },
        { "k.highCutRes", "High res", "Ris. alti" },
        { "k.glitchRange", "Glitch", "Glitch" },
        { "k.delayRange", "Send", "Mandata" },
        { "k.delayTimeFactor", "Time", "Tempo" },
        { "k.delayFeedback", "Feedback", "Feedback" },
        { "k.delayLowCut", "Low cut", "Taglio bassi" },
        { "k.delayLowRes", "Low res", "Ris. bassi" },
        { "k.delayHighCut", "High cut", "Taglio alti" },
        { "k.delayHighRes", "High res", "Ris. alti" },
        { "k.mix", "Mix", "Mix" },
        { "c.sync", "Sync", "Sync" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::envelopefx
