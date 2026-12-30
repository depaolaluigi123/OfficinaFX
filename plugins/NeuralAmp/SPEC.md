<details open>
<summary><b>EN English</b></summary>

# Officina Neural Amp (`Onam`)

**For electric guitar and bass.** Player for neural amplifier and pedal models (`.nam` files, Neural Amp Modeler format) with a cabinet impulse response,
noise gate, compressor, tone control and reverb. VST3 (Fx, Distortion) and LV2. Stereo; with Mono on, the sum of the
inputs is processed once. No model and no impulse response is included.

## Signal flow

input -> compressor -> gain -> neural model -> gate gain (keyed by the raw input) -> EQ -> impulse response -> reverb ->
level.

## Parameters

Knobs go from 0 to 10. Gain, Level, Comp Level, Bass, Mid and Treble are -20..+20 dB with 0 dB at 5.

| Id | Name | Range | Default |
|---|---|---|---|
| gateOn, gateThreshold | Gate | off/on, -80..-20 dB | off, -50 dB |
| compOn, compThreshold, compLevel | Compressor | off/on, -40..0 dB, -20..+20 dB | off, -20 dB, 0 dB |
| gain | Gain (before the model) | 0..10 | 5 |
| eqOn, bass, mid, treble | EQ | off/on, -20..+20 dB | on, 0 dB |
| level | Level | -20..+20 dB | 0 dB |
| reverb, reverbType | Reverb | 0..10; Spring, Room, Plate, Hall | 0, Spring |
| mono, bypass | suite parameters | off/on | off |

With the default values and no file loaded the output is the input, bit for bit. Output peaks above +24 dBFS, which only several boosts together can reach, are bent so that they never pass +30 dBFS.

## Details

- **Compressor:** 4:1, 6 dB knee, 5 ms attack, 120 ms release, peak detector shared by the channels, no automatic make-up.
- **Gate:** 6 dB hysteresis, 1 ms opening, 50 ms hold, 120 ms closing. Its gain is delayed by the model's latency.
- **EQ:** low shelf 130 Hz, peak 650 Hz (Q 0.6), high shelf 2.8 kHz; exactly bypassed with all knobs at 5.
- **Reverb:** 0 is exactly dry; at 10 the reverberated signal is about 3 dB below the dry one.

## Files

- The model and the impulse response are saved with the session as file paths; presets never change them. A missing or
  unusable file stays listed, with a message, and can be replaced or removed with the "x"; the signal passes unchanged.
- **Models:** mono models. A file that states its loudness is matched to -18 dB. A 5 Hz high-pass removes the constant offset many models add. If the host rate differs from the
  model's rate (48 kHz if the file does not say), the audio is resampled and the latency is reported to the host.
- **Impulse responses:** wav, aiff, flac or ogg; channels are averaged; only the first second is used; the energy is
  normalised. No added latency.
- Files are loaded in the background and swapped in with a short fade; before playback or an offline render starts they
  are loaded completely.

## Presets

Default, Clean Compressed, Tight High Gain, Spring Ambience.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Neural Amp (`Onam`)

**Per chitarra elettrica e basso.** Riproduttore di modelli neurali di amplificatori e pedali (file `.nam`, formato Neural Amp Modeler) con risposta
all'impulso della cassa, noise gate, compressore, controllo di tono e riverbero. VST3 (Fx, Distortion) e LV2. Stereo; con
Mono attivo la somma degli ingressi è elaborata una sola volta. Non è incluso alcun modello né alcuna risposta
all'impulso.

## Percorso del segnale

ingresso -> compressore -> gain -> modello neurale -> guadagno del gate (comandato dall'ingresso grezzo) -> EQ ->
risposta all'impulso -> riverbero -> livello.

## Parametri

Le manopole vanno da 0 a 10. Gain, Level, Comp Level, Bass, Mid e Treble valgono -20..+20 dB con 0 dB a 5.

| Id | Nome | Intervallo | Predefinito |
|---|---|---|---|
| gateOn, gateThreshold | Gate | spento/acceso, -80..-20 dB | spento, -50 dB |
| compOn, compThreshold, compLevel | Compressore | spento/acceso, -40..0 dB, -20..+20 dB | spento, -20 dB, 0 dB |
| gain | Gain (prima del modello) | 0..10 | 5 |
| eqOn, bass, mid, treble | EQ | spento/acceso, -20..+20 dB | acceso, 0 dB |
| level | Livello | -20..+20 dB | 0 dB |
| reverb, reverbType | Riverbero | 0..10; Spring, Room, Plate, Hall | 0, Spring |
| mono, bypass | parametri della suite | spento/acceso | spento |

Con i valori predefiniti e senza file caricati l'uscita è identica all'ingresso, bit per bit. I picchi in uscita oltre +24 dBFS, raggiungibili solo sommando più aumenti, vengono piegati in modo da non superare mai +30 dBFS.

## Dettagli

- **Compressore:** 4:1, ginocchio di 6 dB, attacco 5 ms, rilascio 120 ms, rilevatore di picco comune ai due canali,
  nessun recupero automatico del guadagno.
- **Gate:** isteresi di 6 dB, apertura 1 ms, tenuta 50 ms, chiusura 120 ms. Il suo guadagno è ritardato della latenza del
  modello.
- **EQ:** shelving basso 130 Hz, picco 650 Hz (Q 0,6), shelving alto 2,8 kHz; escluso esattamente con tutte le manopole a 5.
- **Riverbero:** 0 è esattamente il segnale diretto; a 10 il segnale riverberato è circa 3 dB sotto quello diretto.

## File

- Il modello e la risposta all'impulso sono salvati con la sessione come percorsi; i preset non li cambiano mai. Un file
  mancante o inutilizzabile resta indicato, con un messaggio, e si può sostituire o togliere con la "x"; il segnale passa
  invariato.
- **Modelli:** modelli mono. Un file che dichiara il proprio loudness è portato a -18 dB. Un passa-alto a 5 Hz toglie la componente continua che molti modelli aggiungono. Se la frequenza di campionamento
  dell'host è diversa da quella del modello (48 kHz se il file non la indica), l'audio viene ricampionato e la latenza è
  comunicata all'host.
- **Risposte all'impulso:** wav, aiff, flac o ogg; i canali sono mediati; si usa solo il primo secondo; l'energia è
  normalizzata. Nessuna latenza aggiunta.
- I file sono caricati in background e inseriti con una breve dissolvenza; prima della riproduzione o di un rendering
  offline sono caricati per intero.

## Preset

Default, Clean Compressed, Tight High Gain, Spring Ambience.

</details>
