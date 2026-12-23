#include "UpwardDownwardCompressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::upwarddownwardcompressor
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.low", "Low level", "Livelli bassi" },
        { "panel.high", "High level", "Livelli alti" },
        { "panel.level", "Slow leveling and gate", "Livellamento lento e gate" },
        { "panel.out", "Output", "Uscita" },
        { "panel.meters", "Meters", "Misuratori" },
        { "k.lowLevel", "Lift", "Sollevamento" },
        { "k.lowThr", "Low thr", "Soglia bassa" },
        { "k.highLevel", "Squash", "Compressione" },
        { "k.highThr", "High thr", "Soglia alta" },
        { "k.gateThr", "Gate thr", "Soglia gate" },
        { "k.outGain", "Output", "Uscita" },
        { "k.ceiling", "Ceiling", "Tetto" },
        { "t.leveler", "Slow leveling", "Livellamento lento" },
        { "t.gate", "Gate guard", "Guardia gate" },
        { "c.speed", "Speed", "Velocit\xc3\xa0" },
        { "choice.Slow", "Slow", "Lenta" },
        { "choice.Medium", "Medium", "Media" },
        { "choice.Fast", "Fast", "Veloce" },
        { "m.out", "OUT", "OUT" },
        { "m.gr", "GR", "GR" },
        { "m.boost", "BOOST", "SALITA" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::upwarddownwardcompressor
