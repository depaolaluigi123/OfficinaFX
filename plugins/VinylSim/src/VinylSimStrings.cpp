#include "VinylSimStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::vinylsim
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.deck", "Playback", "Riproduzione" },
        { "panel.surface", "Surface", "Superficie" },
        { "panel.chain", "Chain and output", "Catena e uscita" },
        { "c.turntable", "Turntable", "Giradischi" },
        { "c.cartridge", "Cartridge", "Testina" },
        { "c.humFreq", "Hum", "Ronzio" },
        { "c.riaaStage", "RIAA", "RIAA" },
        { "c.monitor", "Monitor", "Monitor" },
        { "k.stopEffect", "Stop", "Stop" },
        { "k.generation", "Generation", "Generazione" },
        { "k.armPosition", "Arm", "Braccio" },
        { "k.wowRate", "Wow rate", "Freq. wow" },
        { "k.wowDepth", "Wow", "Wow" },
        { "k.flutterRate", "Flut. rate", "Freq. flutter" },
        { "k.flutterDepth", "Flutter", "Flutter" },
        { "k.phaseDistortion", "Phase", "Fase" },
        { "k.pdLowCut", "PD low", "PD basso" },
        { "k.pdHighCut", "PD high", "PD alto" },
        { "k.noise", "Noise", "Rumore" },
        { "k.crackle", "Crackle", "Crepitio" },
        { "k.clicks", "Clicks", "Click" },
        { "k.clicksDensity", "Clicks density", "Densit\xc3\xa0 click" },
        { "k.scratches", "Scratches", "Graffi" },
        { "k.scratchRate", "Scratches rate", "Frequenza graffi" },
        { "k.hum", "Hum", "Ronzio" },
        { "k.duckNoise", "Duck", "Ducking" },
        { "k.ampQuality", "Amp", "Ampli" },
        { "k.needleQuality", "Needle", "Puntina" },
        { "k.cableQuality", "Cable", "Cavo" },
        { "k.drive", "Drive", "Drive" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "m.out", "OUT", "OUT" },
        { "choice.Modern", "Modern", "Moderno" },
        { "choice.Vintage", "Vintage", "Vintage" },
        { "choice.Old", "Old", "Vecchio" },
        { "choice.Bright", "Bright", "Brillante" },
        { "choice.Neutral", "Neutral", "Neutra" },
        { "choice.Warm", "Warm", "Calda" },
        { "choice.50 Hz", "50 Hz", "50 Hz" },
        { "choice.60 Hz", "60 Hz", "60 Hz" },
        { "choice.Simulated", "Simulated", "Simulata" },
        { "choice.Full", "Full", "Completo" },
        { "choice.Noise only", "Noise only", "Solo rumore" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::vinylsim
