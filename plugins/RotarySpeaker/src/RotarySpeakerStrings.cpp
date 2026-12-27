#include "RotarySpeakerPresets.h"

#include <ofx/core/Translations.h>

namespace ofx::rotary
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "p.rotors", "Rotors", "Rotori" },
        { "p.horn", "Horn", "Tromba" },
        { "p.drum", "Drum", "Tamburo" },
        { "p.amp", "Amplifier", "Amplificatore" },
        { "p.mics", "Microphones & cabinet", "Microfoni e mobile" },
        { "p.output", "Output", "Uscita" },
        { "k.slow", "Slow", "Lento" },
        { "k.fast", "Fast", "Veloce" },
        { "k.accel", "Spin up", "Avvio" },
        { "k.decel", "Spin down", "Frenata" },
        { "k.doppler", "Doppler", "Doppler" },
        { "k.depth", "Level mod", "Mod. livello" },
        { "k.drive", "Drive", "Drive" },
        { "k.tone", "Tone", "Tono" },
        { "k.crossover", "Crossover", "Crossover" },
        { "k.balance", "Balance", "Bilancio" },
        { "k.distance", "Distance", "Distanza" },
        { "k.angle", "Angle", "Angolo" },
        { "k.width", "Width", "Larghezza" },
        { "k.cabinet", "Cabinet", "Mobile" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "k.midi", "MIDI switch", "Cambio via MIDI" },
        { "l.horn", "HORN", "TROMBA" },
        { "l.drum", "DRUM", "TAMBURO" },
        { "choice.Slow", "Slow", "Lento" },
        { "choice.Fast", "Fast", "Veloce" },
        { "choice.Brake", "Brake", "Fermo" },
        { "choice.Mod wheel", "Mod wheel", "Ruota modulazione" },
        { "choice.Sustain pedal", "Sustain pedal", "Pedale sustain" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::rotary
