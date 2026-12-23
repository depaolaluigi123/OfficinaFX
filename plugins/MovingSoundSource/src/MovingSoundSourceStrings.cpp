#include "MovingSoundSourceStrings.h"

#include "MovingSoundSourceCommon.h"

namespace ofx::movingsoundsource
{
namespace
{
    const StringEntry kStrings[] = {
        { "panel.path", "Path", "Percorso" },
        { "panel.cues", "Distance cues", "Indizi di distanza" },
        { "panel.motion", "Motion", "Movimento" },
        { "panel.trigger", "Trigger", "Avvio" },
        { "k.startX", "From X", "Da X" },
        { "k.startY", "From Y", "Da Y" },
        { "k.endX", "To X", "A X" },
        { "k.endY", "To Y", "A Y" },
        { "k.bend", "Path curve", "Curvatura percorso" },
        { "k.trackTime", "Pass duration", "Durata passaggio" },
        { "k.centerTime", "Closest point", "Punto pi\xc3\xb9 vicino" },
        { "k.scale", "Scale", "Scala" },
        { "k.trigThreshold", "Threshold", "Soglia" },
        { "k.gainAmt", "Gain", "Guadagno" },
        { "k.panAmt", "Pan", "Pan" },
        { "k.pitchAmt", "Pitch shift", "Variazione pitch" },
        { "k.airDampAmt", "Air", "Aria" },
        { "k.reverbAmt", "Room", "Stanza" },
        { "k.reverbTime", "Room time", "Tempo stanza" },
        { "k.reverbBright", "Room bright", "Luce stanza" },
        { "k.outGain", "Output", "Uscita" },
        { "t.manualPad", "Start pass", "Avvia passaggio" },
        { "c.sync", "Sync", "Sync" },
        { "c.direction", "Direction", "Direzione" },
        { "c.trigger", "Trigger", "Avvio" },
        { "choice.Forward", "Forward", "Avanti" },
        { "choice.Reverse", "Reverse", "Indietro" },
        { "choice.Ping-pong", "Ping-pong", "Andata e ritorno" },
        { "choice.Manual", "Manual", "Manuale" },
        { "choice.Host play", "Host play", "Play host" },
        { "choice.Input level", "Input level", "Livello ingresso" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::movingsoundsource
