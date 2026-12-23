#include "TremoloVibratoPanStrings.h"

#include "TremoloVibratoPanCommon.h"

#include <ofx/core/Translations.h>

namespace ofx::tremolovibratopan
{
namespace
{
    const StringEntry kStrings[] = {
        { "panel.lfo", "LFO", "LFO" },
        { "panel.am", "Tremolo", "Tremolo" },
        { "panel.fm", "Vibrato", "Vibrato" },
        { "panel.pan", "Auto-pan", "Auto-pan" },

        { "k.rate", "Rate", "Velocit\xc3\xa0" },
        { "k.xFactor", "Pan rate x", "Vel. pan x" },
        { "k.amDepth", "Depth", "Profondit\xc3\xa0" },
        { "k.amPhase", "Phase", "Fase" },
        { "k.fmDepth", "Depth", "Profondit\xc3\xa0" },
        { "k.fmPhase", "Phase", "Fase" },
        { "k.panRange", "Width", "Larghezza" },
        { "k.panCenter", "Offset", "Spostamento" },
        { "k.mix", "Mix", "Mix" },
        { "k.gain", "Gain", "Guadagno" },

        { "t.amOn", "AM on", "AM attivo" },
        { "t.fmOn", "FM on", "FM attivo" },
        { "t.panOn", "Pan on", "Pan attivo" },

        { "c.waveform", "Waveform", "Forma d'onda" },
        { "c.sync", "Sync", "Sync" },

        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::tremolovibratopan
