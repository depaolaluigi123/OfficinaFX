#include "ReverbStrings.h"

#include "ReverbCommon.h"

namespace ofx::reverb
{
namespace
{
    const StringEntry kStrings[] = {
        // panels
        { "panel.reverb", "Reverb", "Riverbero" },
        { "panel.early", "Early reflections", "Prime riflessioni" },
        { "panel.tail", "Tail and damping", "Coda e smorzamento" },
        { "panel.colour", "Stereo and colour", "Stereo e colore" },
        { "panel.eq", "Output EQ", "EQ di uscita" },
        { "panel.dynamics", "Dynamics", "Dinamica" },
        { "panel.mix", "Input and mix", "Ingresso e mix" },

        // choice captions
        { "c.algorithm", "Algorithm", "Algoritmo" },
        { "c.plateType", "Plate type", "Tipo di piastra" },
        { "c.preDelaySync", "Pre-delay sync", "Sync pre-delay" },
        { "c.erModel", "Reflection model", "Modello riflessioni" },
        { "c.dynMode", "Mode", "Modo" },

        // toggles
        { "t.freeze", "Freeze", "Congela" },
        { "t.wetOnly", "Wet only", "Solo wet" },

        // knobs: reverb
        { "k.preDelay", "Pre-delay", "Pre-delay" },
        { "k.size", "Size", "Dimensione" },
        { "k.decay", "Decay", "Decadimento" },
        { "k.buildup", "Build-up", "Crescita" },
        { "k.diffusion", "Diffusion", "Diffusione" },
        { "k.density", "Density", "Densit\xc3\xa0" },
        { "k.damper", "Damper", "Smorzatore" },
        // early reflections
        { "k.earlyLevel", "Early level", "Liv. riflessioni" },
        { "k.distance", "Distance", "Distanza" },
        { "k.roomSize", "Room size", "Dim. stanza" },
        { "k.roomVariation", "Variation", "Variazione" },
        { "k.erAbsorb", "Absorption", "Assorbimento" },
        { "k.erLowCut", "Low cut", "Taglio bassi" },
        // tail
        { "k.tailLevel", "Tail level", "Liv. coda" },
        { "k.lowRatio", "Low decay", "Decad. bassi" },
        { "k.lowFreq", "Low freq", "Freq. bassi" },
        { "k.highRatio", "High decay", "Decad. alti" },
        { "k.highFreq", "High freq", "Freq. alti" },
        { "k.modRate", "Mod rate", "Vel. mod." },
        { "k.modDepth", "Mod depth", "Prof. mod." },
        // stereo and colour
        { "k.width", "Width", "Ampiezza" },
        { "k.decorrelation", "Decorrelation", "Decorrelaz." },
        { "k.drive", "Drive", "Drive" },
        { "k.analog", "Analog", "Analogico" },
        // output EQ
        { "k.lsFreq", "Low shelf", "Shelf bassi" },
        { "k.lsGain", "Low gain", "Gain bassi" },
        { "k.lbFreq", "Low bell", "Campana bassa" },
        { "k.lbGain", "Bell gain", "Gain campana" },
        { "k.lbQ", "Bell Q", "Q campana" },
        { "k.hbFreq", "High bell", "Campana alta" },
        { "k.hbGain", "Bell gain", "Gain campana" },
        { "k.hbQ", "Bell Q", "Q campana" },
        { "k.hsFreq", "High shelf", "Shelf alti" },
        { "k.hsGain", "High gain", "Gain alti" },
        // dynamics
        { "k.dynThr", "Threshold", "Soglia" },
        { "k.dynRange", "Range", "Gamma" },
        { "k.dynRecovery", "Recovery", "Recupero" },
        // mix
        { "k.inLowCut", "In low cut", "Taglio in basso" },
        { "k.inHighCut", "In high cut", "Taglio in alto" },
        { "k.wetDry", "Wet/dry", "Wet/dry" },
        { "k.dry", "Dry", "Dry" },
        { "k.wet", "Wet", "Wet" },

        // choice items
        { "choice.Room", "Room", "Stanza" },
        { "choice.Hall", "Hall", "Sala" },
        { "choice.Chamber", "Chamber", "Camera" },
        { "choice.Plate", "Plate", "Piastra" },
        { "choice.Ambience", "Ambience", "Ambiente" },
        { "choice.Church", "Church", "Chiesa" },
        { "choice.Spring-like", "Spring-like", "A molla" },
        { "choice.Reverse", "Reverse", "Inverso" },
        { "choice.Gated", "Gated", "Gated" },
        { "choice.Non-linear", "Non-linear", "Non lineare" },
        { "choice.Bloom", "Bloom", "Fioritura" },
        { "choice.Vintage Digital", "Vintage Digital", "Digitale vintage" },
        { "choice.Plate A", "Plate A", "Piastra A" },
        { "choice.Plate B", "Plate B", "Piastra B" },
        { "choice.Plate C", "Plate C", "Piastra C" },
        { "choice.Plate D", "Plate D", "Piastra D" },
        { "choice.Small room", "Small room", "Stanza piccola" },
        { "choice.Large room", "Large room", "Stanza grande" },
        { "choice.Studio", "Studio", "Studio" },
        { "choice.Stage", "Stage", "Palco" },
        { "choice.Duck", "Duck", "Duck" },
        { "choice.Expand", "Expand", "Espandi" },

        // meters and displays
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.dyn", "DYN", "DIN" },
        { "v.decayCurve", "Decay time vs frequency", "Decadimento / frequenza" },
        { "v.timeline", "Time structure", "Struttura temporale" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::reverb
