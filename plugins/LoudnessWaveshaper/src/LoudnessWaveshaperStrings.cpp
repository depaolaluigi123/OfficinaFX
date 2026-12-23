#include "LoudnessWaveshaperStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::loudnesswaveshaper
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.shaper", "Shaper", "Modellatore" },
        { "panel.out", "Output", "Uscita" },
        { "panel.meters", "Meters", "Misuratori" },
        { "k.inGain", "Input", "Ingresso" },
        { "k.effect", "Effect amount", "Quantit\xc3\xa0 effetto" },
        { "k.curve", "Shape", "Forma" },
        { "k.outGain", "Output", "Uscita" },
        { "t.bandSplit", "3-band", "3 bande" },
        { "t.clip0dB", "Clip 0 dB", "Clip 0 dB" },
        { "t.inOn", "Active", "Attivo" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::loudnesswaveshaper
