#include "StereoRouterStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::stereoRouter
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "sr.p.left", "Left input", "Ingresso sinistro" },
        { "sr.p.right", "Right input", "Ingresso destro" },
        { "sr.p.out", "Output", "Uscita" },
        { "sr.p.meters", "Meters", "Misuratori" },
        { "sr.s.toLeft", "To the left output", "Verso l'uscita sinistra" },
        { "sr.s.toRight", "To the right output", "Verso l'uscita destra" },
        { "sr.s.gain", "Gain", "Guadagno" },
        { "sr.t.invL", "Invert L", "Inverti S" },
        { "sr.t.invR", "Invert R", "Inverti D" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::stereoRouter
