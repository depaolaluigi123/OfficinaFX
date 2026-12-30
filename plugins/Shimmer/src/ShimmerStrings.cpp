#include "ShimmerPresets.h"

#include "Sync.h"

namespace ofx::shimmer
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "p.picture", "Tail", "Coda" },
        { "p.voiceA", "Voice A", "Voce A" },
        { "p.voiceB", "Voice B", "Voce B" },
        { "p.shimmer", "Shimmer", "Shimmer" },
        { "p.space", "Space", "Spazio" },
        { "p.colour", "Colour & movement", "Colore e movimento" },
        { "p.output", "Output", "Uscita" },
        { "k.interval", "Interval", "Intervallo" },
        { "k.fine", "Fine", "Fine" },
        { "k.level", "Level", "Livello" },
        { "k.amount", "Amount", "Quantit\xc3\xa0" },
        { "k.build", "Build-up", "Ritardo salita" },
        { "k.freeze", "Freeze", "Blocca" },
        { "k.decay", "Decay", "Decadimento" },
        { "k.size", "Size", "Dimensione" },
        { "k.preDelay", "Pre delay", "Pre ritardo" },
        { "k.preSync", "Pre delay sync", "Sync pre ritardo" },
        { "k.diffusion", "Diffusion", "Diffusione" },
        { "k.dampLow", "Low damp", "Smorza bassi" },
        { "k.dampHigh", "High damp", "Smorza alti" },
        { "k.modDepth", "Mod depth", "Profondit\xc3\xa0" },
        { "k.modRate", "Mod rate", "Velocit\xc3\xa0" },
        { "k.tone", "Tone", "Tono" },
        { "k.duck", "Ducking", "Ducking" },
        { "k.width", "Width", "Larghezza" },
        { "k.mix", "Mix", "Mix" },
        { "t.time", "seconds", "secondi" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
    sync::registerStrings();
}
} // namespace ofx::shimmer
