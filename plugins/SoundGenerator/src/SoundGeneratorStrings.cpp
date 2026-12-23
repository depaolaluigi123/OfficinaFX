#include "SoundGeneratorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::soundgenerator
{
namespace
{
    using ofx::StringEntry;
    // Sine, Square, Triangle, Left and Right come from the suite table.
    const StringEntry kStrings[] = {
        { "p.generator", "Generator", "Generatore" },
        { "p.signal", "Signal", "Segnale" },
        { "p.output", "Output", "Uscita" },
        { "k.frequency", "Frequency", "Frequenza" },
        { "k.frequency1", "Frequency 1", "Frequenza 1" },
        { "k.frequency2", "Frequency 2", "Frequenza 2" },
        { "k.level", "Level", "Livello" },
        { "k.sweepStart", "Start", "Inizio" },
        { "k.sweepEnd", "End", "Fine" },
        { "k.sweepTime", "Time", "Durata" },
        { "k.impulseRate", "Rate", "Cadenza" },
        { "k.channels", "Channels", "Canali" },
        { "t.loop", "Loop", "Ripeti" },
        { "t.addInput", "Add input", "Somma ingresso" },
        { "t.on", "ON", "ATTIVO" },
        { "t.off", "OFF", "SPENTO" },
        { "t.warning", "Lower the volume first", "Abbassa prima il volume" },
        { "t.noSettings", "No more settings", "Nessun altro parametro" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Saw", "Saw", "Dente di sega" },
        { "choice.White Noise", "White Noise", "Rumore bianco" },
        { "choice.Pink Noise", "Pink Noise", "Rumore rosa" },
        { "choice.Brown Noise", "Brown Noise", "Rumore marrone" },
        { "choice.Sweep", "Sweep", "Sweep" },
        { "choice.Impulses", "Impulses", "Impulsi" },
        { "choice.Two Tones", "Two Tones", "Due toni" },
        { "choice.Both", "Both", "Entrambi" },
        { "choice.Opposite", "Opposite", "Fase opposta" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::soundgenerator
