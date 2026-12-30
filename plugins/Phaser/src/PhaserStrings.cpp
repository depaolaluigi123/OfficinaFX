#include "PhaserStrings.h"

#include "PhaserCommon.h"

#include <ofx/core/Translations.h>

namespace ofx::phaser
{
namespace
{
    const StringEntry kStrings[] = {
        { "panel.sweep", "Sweep", "Sweep" },
        { "panel.feedback", "Feedback network", "Rete di feedback" },
        { "panel.output", "Output", "Uscita" },

        { "k.notches", "Notch count", "Avvallamenti" },
        { "k.minFreq", "Sweep low", "Sweep min" },
        { "k.maxFreq", "Sweep high", "Sweep max" },
        { "k.rate", "Rate", "Velocit\xc3\xa0" },
        { "k.depth", "Depth", "Profondit\xc3\xa0" },
        { "k.stereo", "Stereo", "Stereo" },
        { "k.feedback", "Feedback", "Feedback" },
        { "k.fbDelay", "Fb delay", "Ritardo fb" },
        { "k.fbDecay", "Fb decay", "Decadimento fb" },
        { "k.fbDensity", "Feedback diffusion", "Diffusione fb" },
        { "k.fbLowCut", "Fb low cut", "Taglio bassi fb" },
        { "k.fbHighCut", "Fb high cut", "Taglio alti fb" },
        { "k.preDelay", "Pre-delay", "Pre-delay" },
        { "k.mix", "Mix", "Mix" },
        { "k.gain", "Gain", "Guadagno" },

        { "t.invFeedback", "Invert feedback", "Inverti feedback" },
        { "t.pause", "Pause sweep", "Ferma sweep" },

        { "c.waveform", "Waveform", "Forma d'onda" },
        { "c.sync", "Sync", "Sync" },
        { "c.wetMode", "Output mode", "Modo uscita" },

        { "c.stages", "Stages", "Stadi" },
        { "choice.Stages", "Stages", "Stadi" },
        { "choice.Notches", "Notches", "Avvallamenti" },
        { "choice.2", "2", "2" },
        { "choice.4", "4", "4" },
        { "choice.6", "6", "6" },
        { "choice.8", "8", "8" },
        { "choice.Mix", "Mix", "Mix" },
        { "choice.Wet only", "Wet only", "Solo wet" },

        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::phaser
