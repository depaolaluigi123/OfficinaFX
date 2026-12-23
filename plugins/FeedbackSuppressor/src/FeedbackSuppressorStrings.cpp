#include "FeedbackSuppressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::feedbacksuppressor
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.detect", "Detection", "Rilevamento" },
        { "panel.notch", "Notch filters", "Filtri notch" },
        { "panel.list", "Active notches", "Notch attivi" },
        { "panel.meters", "Out", "Usc." },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.maxNotches", "Max notches", "Notch max" },
        { "k.depth", "Depth", "Profondit\xc3\xa0" },
        { "k.width", "Width", "Larghezza" },
        { "k.release", "Release", "Rilascio" },
        { "k.out", "Output", "Uscita" },
        { "c.mode", "Mode", "Modalit\xc3\xa0" },
        { "t.reset", "Reset", "Azzera" },
        { "choice.Setup", "Setup", "Taratura" },
        { "choice.Live", "Live", "Dal vivo" },
        { "m.out", "OUT", "USC" },
        { "fb.locked", "lock", "blocc." },
        { "fb.fixed", "fixed", "fisso" },
        { "fb.hint", "Click: lock a notch. Right-click: delete it.", "Clic: blocca un notch. Clic destro: eliminalo." },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::feedbacksuppressor
