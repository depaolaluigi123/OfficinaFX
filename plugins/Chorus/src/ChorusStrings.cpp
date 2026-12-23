#include "ChorusStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::chorus
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.voices", "Voices", "Voci" },
        { "p.modulation", "Modulation", "Modulazione" },
        { "p.stereoTone", "Stereo & tone", "Stereo e tono" },
        { "p.output", "Output", "Uscita" },
        { "k.voices", "Voices", "Voci" },
        { "k.rate", "Rate", "Velocit\xc3\xa0" },
        { "k.depth", "Depth", "Profondit\xc3\xa0" },
        { "k.delay", "Delay", "Ritardo" },
        { "k.width", "Width", "Larghezza" },
        { "k.lowCut", "Low cut", "Taglio" },
        { "k.tone", "Tone", "Tono" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Chorus", "Chorus", "Chorus" },
        { "choice.Ensemble", "Ensemble", "Ensemble" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::chorus
