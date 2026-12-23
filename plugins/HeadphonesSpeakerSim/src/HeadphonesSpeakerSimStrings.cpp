#include "HeadphonesSpeakerSimStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::headphonesspeakersim
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.speakers", "Speakers", "Altoparlanti" },
        { "p.space", "Space", "Spazio" },
        { "p.output", "Output", "Uscita" },
        { "k.angle", "Angle", "Angolo" },
        { "k.distance", "Distance", "Distanza" },
        { "k.room", "Room", "Stanza" },
        { "k.headSize", "Head", "Testa" },
        { "k.bassTone", "Bass", "Bassi" },
        { "k.amount", "Amount", "Quantit\xc3\xa0" },
        { "k.check", "Check", "Controllo" },
        { "k.outGain", "Output", "Uscita" },
        { "hp.banner", "Listening aid: remove it or bypass it before exporting or bouncing.",
          "Aiuto all'ascolto: toglilo o bypassalo prima di esportare o fare il bounce." },
        { "hp.left", "L", "S" },
        { "hp.right", "R", "D" },
        { "hp.hint", "Drag a speaker", "Trascina un altoparlante" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Mono", "Mono", "Mono" },
        { "choice.Sides", "Sides", "Laterali" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::headphonesspeakersim
