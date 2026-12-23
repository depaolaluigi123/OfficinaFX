#include "NoiseProfileReductionStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::noiseprofilereduction
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "np.panel.noise", "Noise to remove", "Rumore da togliere" },
        { "np.panel.clean", "Cleaning", "Pulizia" },
        { "np.panel.time", "Timing", "Tempi" },
        { "np.panel.shape", "Profile shape", "Forma del profilo" },
        { "np.panel.levels", "Levels", "Livelli" },
        { "np.threshold", "Threshold", "Soglia" },
        { "np.reduction", "Reduction", "Riduzione" },
        { "np.attack", "Attack", "Attacco" },
        { "np.release", "Release", "Rilascio" },
        { "np.freq", "From", "Da" },
        { "np.width", "Width", "Larghezza" },
        { "np.clearCurve", "Clear curve", "Azzera curva" },
        { "np.point", "Point", "Punto" },
        { "np.pt.on", "On", "Attivo" },
        { "np.pt.type", "Type", "Tipo" },
        { "np.pt.slope", "Slope", "Pendenza" },
        { "np.pt.freq", "Frequency", "Frequenza" },
        { "np.pt.gain", "Gain (dB)", "Guadagno (dB)" },
        { "np.pt.q", "Q", "Q" },
        { "np.curve.points", "Curve", "Curva" },
        { "np.gain", "Amount", "Quantit\xc3\xa0" },
        { "np.source", "Profile", "Profilo" },
        { "np.resolution", "Frequency detail", "Dettaglio in frequenza" },
        { "np.listen", "Listen to", "Ascolta" },
        { "np.meter.removed", "CUT", "TOLTO" },
        { "np.meter.output", "OUT", "OUT" },
        { "np.learn", "Learn", "Impara" },
        { "np.learning", "Learning", "In ascolto" },
        { "np.file", "File", "File" },
        { "np.save", "Save the learned profile...", "Salva il profilo appreso..." },
        { "np.load", "Load a profile...", "Carica un profilo..." },
        { "np.loadError", "This file does not contain a noise profile.", "Questo file non contiene un profilo di rumore." },
        { "np.saveError", "The profile could not be saved.", "Non \xc3\xa8 stato possibile salvare il profilo." },
        { "np.curve.profile", "Profile", "Profilo" },
        { "np.curve.removed", "Removed", "Tolto" },
        { "np.curve.output", "Output", "Uscita" },
        { "np.hint.learning", "Play a passage with only the noise, then press Learning again",
          "Riproduci un passaggio con il solo rumore, poi premi di nuovo In ascolto" },
        { "np.hint.empty", "This profile is empty: press Learn while only the noise plays (White is used meanwhile)",
          "Questo profilo \xc3\xa8 vuoto: premi Impara mentre suona il solo rumore (intanto si usa Bianco)" },
        { "np.hint.builtIn", "Built-in profile: raise Threshold until the dashed line is above the noise, or press Learn",
          "Profilo predefinito: alza Soglia finch\xc3\xa9 la linea tratteggiata supera il rumore, o premi Impara" },
        { "np.hint.ready", "Learned profile: raise Threshold until the line is above the noise (10-20 dB); raise Reduction only if needed",
          "Profilo appreso: alza Soglia finch\xc3\xa9 la linea supera il rumore (10-20 dB); alza Riduzione solo se serve" },
        { "np.hint.curve", "Double click on the graph to add a point: up removes more noise there, down removes less",
          "Doppio clic sul grafico per aggiungere un punto: in alto toglie pi\xc3\xb9 rumore in quella zona, in basso ne toglie meno" },
        { "np.hint.difference", "You are hearing only what is removed", "Stai ascoltando solo ci\xc3\xb2 che viene tolto" },
        { "choice.Low", "Low", "Bassa" },
        { "choice.Med", "Med", "Media" },
        { "choice.High", "High", "Alta" },
        { "choice.Result", "Result", "Risultato" },
        { "choice.Removed", "Removed", "Tolto" },
        { "choice.Profile A", "Learned A", "Appreso A" },
        { "choice.Profile B", "Learned B", "Appreso B" },
        { "choice.White", "White", "Bianco" },
        { "choice.Pink", "Pink", "Rosa" },
        { "choice.Tape hiss", "Tape hiss", "Fruscio nastro" },
        { "choice.Vinyl", "Vinyl", "Vinile" },
        { "choice.Ventilation", "Ventilation", "Ventilazione" },
        { "choice.Rumble", "Rumble", "Rombo" },
        { "choice.Fan", "Fan", "Ventola" },
        { "choice.Treble", "Treble", "Acuti" },
        { "choice.Curve", "Curve", "Curva" },
        { "choice.Bell", "Bell", "Campana" },
        { "choice.Low cut", "Low cut", "Taglio bassi" },
        { "choice.High cut", "High cut", "Taglio alti" },
        { "choice.Tilt shelf", "Tilt shelf", "Inclinazione" },
        { "choice.6 dB/oct", "6 dB/oct", "6 dB/ott" },
        { "choice.12 dB/oct", "12 dB/oct", "12 dB/ott" },
        { "choice.18 dB/oct", "18 dB/oct", "18 dB/ott" },
        { "choice.24 dB/oct", "24 dB/oct", "24 dB/ott" },
        { "choice.30 dB/oct", "30 dB/oct", "30 dB/ott" },
        { "choice.36 dB/oct", "36 dB/oct", "36 dB/ott" },
        { "choice.48 dB/oct", "48 dB/oct", "48 dB/ott" },
        { "choice.72 dB/oct", "72 dB/oct", "72 dB/ott" },
        { "choice.96 dB/oct", "96 dB/oct", "96 dB/ott" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::noiseprofilereduction
