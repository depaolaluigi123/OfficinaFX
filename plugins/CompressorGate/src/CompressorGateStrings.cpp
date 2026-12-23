#include "CompressorGateStrings.h"

namespace ofx::compressorgate
{
namespace
{
    const StringEntry kStrings[] = {
        // panels
        { "panel.input", "Input", "Ingresso" },
        { "panel.comp", "Compressor", "Compressore" },
        { "panel.gate", "Gate / Expander", "Gate / Expander" },
        { "panel.sidechain", "Sidechain", "Sidechain" },
        { "panel.output", "Output", "Uscita" },
        { "panel.transfer", "Transfer curve", "Curva di trasferimento" },

        // knobs
        { "k.inL", "Input L", "Ingr. L" },
        { "k.inR", "Input R", "Ingr. R" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.ratio", "Ratio", "Rapporto" },
        { "k.knee", "Knee", "Knee" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.autoRel", "Auto Rel", "Ril. auto" },
        { "k.makeup", "Makeup", "Makeup" },
        { "k.open", "Open", "Apertura" },
        { "k.close", "Close", "Chiusura" },
        { "k.range", "Range", "Profondit\xc3\xa0" },
        { "k.expRatio", "Exp Ratio", "Rapp. Exp" },
        { "k.hold", "Hold", "Hold" },
        { "k.freq", "Freq", "Freq" },
        { "k.q", "Q", "Q" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },

        // toggles
        { "t.on", "On", "On" },
        { "t.auto", "Auto", "Auto" },
        { "t.listen", "Listen", "Ascolto" },
        { "t.lookahead", "Lookahead", "Lookahead" },

        // choice captions
        { "c.scSource", "SC Source", "Sorgente SC" },
        { "c.key", "Key", "Chiave" },
        { "c.filterMode", "SC Filter", "Filtro SC" },
        { "c.filterType", "Type", "Tipo" },
        { "c.detector", "Detector", "Rilevatore" },

        // choice items (keyed by the English parameter text)
        { "choice.Internal", "Internal", "Interno" },
        { "choice.External", "External", "Esterno" },
        { "choice.Linked", "Linked", "Collegato" },
        { "choice.Left", "Left", "Sinistro" },
        { "choice.Right", "Right", "Destro" },
        { "choice.Dual", "Dual", "Doppio" },
        { "choice.Wideband", "Wideband", "Banda larga" },
        { "choice.Sidechain", "Sidechain", "Sidechain" },
        { "choice.Split", "Split", "Split" },
        { "choice.Low-pass", "Low-pass", "Passa-basso" },
        { "choice.High-pass", "High-pass", "Passa-alto" },
        { "choice.Band-pass", "Band-pass", "Passa-banda" },
        { "choice.Notch", "Notch", "Elimina-banda" },
        { "choice.Peak", "Peak", "Picco" },
        { "choice.RMS", "RMS", "RMS" },
        { "choice.Gate", "Gate", "Gate" },
        { "choice.Expander", "Expander", "Expander" },

        // meters and graph
        { "m.in", "IN", "IN" },
        { "m.gr", "GR", "GR" },
        { "m.out", "OUT", "OUT" },
        { "g.in", "In", "Ingr." },
        { "g.out", "Out", "Usc." },
        { "g.gr", "Reduction", "Riduzione" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
}
} // namespace ofx::compressorgate
