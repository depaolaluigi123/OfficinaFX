#include "DriveStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::drive
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.shape", "Shaper", "Saturatore" },
        { "panel.bands", "Bands", "Bande" },
        { "panel.output", "Output", "Uscita" },
        { "c.bands", "Bands", "Bande" },
        { "c.shape", "Shape", "Forma" },
        { "k.harmonics", "Even / odd", "Pari / dispari" },
        { "k.tone", "Tone", "Tono" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "t.autoGain", "Auto gain", "Guadagno auto" },
        { "k.crossover1", "Split 1", "Taglio 1" },
        { "k.crossover2", "Split 2", "Taglio 2" },
        { "k.crossover3", "Split 3", "Taglio 3" },
        { "k.drive1", "Drive 1", "Drive 1" },
        { "k.drive2", "Drive 2", "Drive 2" },
        { "k.drive3", "Drive 3", "Drive 3" },
        { "k.drive4", "Drive 4", "Drive 4" },
        { "k.post1", "Post 1", "Post 1" },
        { "k.post2", "Post 2", "Post 2" },
        { "k.post3", "Post 3", "Post 3" },
        { "k.post4", "Post 4", "Post 4" },
        { "choice.1 band", "1 band", "1 banda" },
        { "choice.4 bands", "4 bands", "4 bande" },
        { "choice.Tube", "Tube", "Valvola" },
        { "choice.Tape", "Tape", "Nastro" },
        { "choice.Transistor", "Transistor", "Transistor" },
        { "choice.Fuzz", "Fuzz", "Fuzz" },
        { "choice.Fold", "Fold", "Piega" },
        { "choice.Rectify", "Rectify", "Raddrizza" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.bands", "BAND 1-4", "BANDA 1-4" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::drive
