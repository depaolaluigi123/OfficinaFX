[English](SPEC.md) | **Italiano**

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
