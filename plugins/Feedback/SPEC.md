<details open>
<summary><b>EN English</b></summary>

# Officina Feedback (`Ohwl`)

The musical howl of an instrument close to a loud amplifier: hold a note and it grows. VST3 and LV2, Fx Distortion.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Engine | Tone, String | Tone |
| Harmonic | Unison, Octave, Fifth, Two octaves, Auto (unison, then octave, then 3x while the note is held) | Unison |
| Onset / Swell / Decay time | 50..3000 / 50..3000 / 20..3000 ms | 300 / 400 / 100 |
| Amount / Sensitivity | 0..100 % | 50 / 50 |
| Vibrato rate / depth | 0.5..10 Hz / 0..100 ct | 5.5 / 0 |
| Drive and tone on / Drive / Tone (direct sound) | on/off, 0..100 % | on / 40 / 60 |
| Feedback tone | 500..12000 Hz (12000 = open) | 12000 |
| Hold | on keeps the howl as it is (on screen: held while the mouse is down; Latch makes it a switch) | off |
| Instrument range | Guitar (70..1400 Hz), Bass (30..500), Wide (40..1400) | Wide |
| Mix / Output | 0..100 % / -24..+12 dB | 100 / 0 |

Factory presets: Default, Singing Sustain, Quick Octave, Bass Drone.

## DSP
A note follower (shared with the Octaver and the Rig Chain: windows of 22 to 80 ms) takes the pitch of the held note; after the onset time the howl swells in, at a level that follows the playing.
Tone: a sine at the harmonic (equal to the Rig Chain pedal at default settings). String: a resonant loop tuned to the
harmonic, excited by the signal and limited by saturation. For the fifth, which the input does not contain, the String loop is
excited by a sine at that pitch. Silent input gives silent output (except while Hold is on).

## Latency
None.

## Known limits
One note at a time: chords are not followed reliably. Hold stays a plain on/off parameter, so it can be automated or mapped
to a controller in the host.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Feedback (`Ohwl`)

Il fischio musicale di uno strumento vicino a un amplificatore forte: tieni una nota e cresce. VST3 e LV2, Fx Distortion.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Motore | Tono, Corda | Tono |
| Armonica | Unisono, Ottava, Quinta, Due ottave, Automatica (unisono, poi ottava, poi 3x se la nota è tenuta) | Unisono |
| Inizio / Crescendo / Decadimento | 50..3000 / 50..3000 / 20..3000 ms | 300 / 400 / 100 |
| Quantità / Sensibilità | 0..100 % | 50 / 50 |
| Vibrato velocità / profondità | 0,5..10 Hz / 0..100 cent | 5,5 / 0 |
| Drive e tono acceso / Drive / Tono (suono diretto) | sì/no, 0..100 % | sì / 40 / 60 |
| Tono del fischio | 500..12000 Hz (12000 = aperto) | 12000 |
| Tieni | acceso, il fischio resta com'è (a schermo: attivo finché il mouse è premuto; Fisso lo rende un interruttore) | spento |
| Strumento | Chitarra (70..1400 Hz), Basso (30..500), Ampio (40..1400) | Ampio |
| Mix / Uscita | 0..100 % / -24..+12 dB | 100 / 0 |

Preset: Default, Singing Sustain, Quick Octave, Bass Drone.

## DSP
Un inseguitore di note (lo stesso di Octaver e Rig Chain: finestre da 22 a 80 ms) prende l'intonazione della nota tenuta; passato il tempo di inizio il fischio cresce, con un livello che segue il
suono. Tono: una sinusoide sull'armonica (uguale al pedale della Rig Chain con le regolazioni predefinite). Corda: un anello
risonante accordato sull'armonica, eccitato dal segnale e limitato dalla saturazione. Per la quinta, assente nell'ingresso,
l'anello è eccitato da una sinusoide a quell'altezza. Ingresso muto, uscita muta (salvo con Tieni acceso).

## Latenza
Nessuna.

## Limiti noti
Una nota alla volta: gli accordi non vengono seguiti in modo affidabile. Tieni resta un normale parametro acceso/spento, quindi si può automatizzare
o assegnare a un controllo nell'host.

</details>
