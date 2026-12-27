#include "VibePresets.h"

#include "Sync.h"

namespace ofx::vibe
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "p.lamp", "Lamp & response", "Lampada e risposta" },
        { "p.sweep", "Sweep", "Movimento" },
        { "p.stages", "Stages", "Stadi" },
        { "p.output", "Output", "Uscita" },
        { "k.speed", "Speed", "Velocit\xc3\xa0" },
        { "k.sync", "Sync", "Sync" },
        { "k.intensity", "Intensity", "Intensit\xc3\xa0" },
        { "k.asymmetry", "Asymmetry", "Asimmetria" },
        { "k.inertia", "Inertia", "Inerzia" },
        { "k.centre", "Centre", "Centro" },
        { "k.spread", "Spread", "Apertura" },
        { "k.feedback", "Feedback", "Retroazione" },
        { "k.drive", "Drive", "Drive" },
        { "k.phase", "Stereo phase", "Fase stereo" },
        { "k.mix", "Mix", "Mix" },
        { "k.volume", "Volume", "Volume" },
        { "choice.Chorus", "Chorus", "Chorus" },
        { "choice.Vibrato", "Vibrato", "Vibrato" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
    sync::registerStrings();
}
} // namespace ofx::vibe
