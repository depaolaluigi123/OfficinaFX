#include "OctaverPresets.h"

#include <ofx/core/Translations.h>

namespace ofx::octaver
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "p.voices", "Voices", "Voci" },
        { "p.subs", "Octaves below", "Ottave sotto" },
        { "p.direct", "Direct & upper", "Diretto e superiori" },
        { "p.output", "Output", "Uscita" },
        { "v.sub2", "-2 OCT", "-2 OTT" },
        { "v.sub1", "-1 OCT", "-1 OTT" },
        { "v.dry", "DIRECT", "DIRETTO" },
        { "v.up1", "+1 OCT", "+1 OTT" },
        { "v.up2", "+2 OCT", "+2 OTT" },
        { "k.level", "Level", "Livello" },
        { "k.pan", "Pan", "Pan" },
        { "k.subTone", "Sub tone", "Tono sub" },
        { "k.subDrive", "Sub drive", "Drive sub" },
        { "k.sensitivity", "Tracking", "Aggancio" },
        { "k.lowCut", "Low cut", "Taglio" },
        { "k.upTone", "Up tone", "Tono alte" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "t.monoHint", "Mono: one note at a time", "Mono: una nota alla volta" },
        { "t.polyHint", "Poly: chords welcome", "Poly: anche gli accordi" },
        { "choice.Mono", "Mono", "Mono" },
        { "choice.Poly", "Poly", "Poly" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::octaver
