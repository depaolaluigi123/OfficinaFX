<details open>
<summary><b>EN English</b></summary>

# Officina Amp (`Oamp`)

Guitar and bass amplifier chain: noise gate, compressor, wah, pedal (boost, overdrive, fuzz), four amplifier channels (Clean, Crunch, Lead, Bass) with a passive tone stack, a push-pull power stage with supply sag, a cabinet and microphone model (built-in or a user impulse response), and a tuner. VST3 (Fx, Distortion), receives MIDI (wah by controller). Mono sum at the input, identical signal on both outputs.

## Signal flow

input gain -> mono sum -> gate -> compressor -> wah -> [oversampler: pedal -> head: coupling, bright, stage 1, stage 2, (Lead: stage 3), tone stack, master, power stage] -> power output (presence, transformer limits) -> cabinet -> output gain -> L/R.
With the tuner on, the raw mono input feeds the pitch detector and the output is muted.

## Parameters

| Id | Name | Range | Default |
|---|---|---|---|
| input | Input | -24..+24 dB | 0 |
| gateOn, gateThreshold | Gate | off/on, -80..-20 dB | off, -60 |
| compOn, compAmount | Compressor | off/on, 0..100 % | off, 40 |
| wahMode | Wah mode | Off, Pedal, Auto, MIDI | Off |
| wahPosition | Wah position | 0..100 % | 50 |
| wahSens | Wah sensitivity (Auto) | 0..100 % | 50 |
| pedal | Pedal | Off, Boost, Overdrive, Fuzz | Off |
| pedalDrive, pedalTone, pedalLevel | Pedal controls | 0..100 %, 0..100 %, -24..+24 dB | 40, 50, 0 |
| channel | Channel | Clean, Crunch, Lead, Bass | Crunch |
| gain, bass, mid, treble, presence, master | Head | 0..10 | 5 |
| sag | Supply sag | 0..100 % | 30 |
| bright | Bright | off/on | off |
| cabinet | Cabinet | Off, Open 1x12, Combo 2x10, Closed 4x12, Bass 4x10, File | Closed 4x12 |
| micPosition | Mic position (centre to edge) | 0..100 % | 35 |
| micDistance | Mic distance | 0..100 % | 15 |
| quality | Oversampling | 2x, 4x, 8x | 4x |
| tunerOn | Tuner (mutes the output) | off/on | off |
| output | Output | -24..+24 dB | 0 |

The gate and the compressor are off by default. `tunerOn` is not stored in presets. The impulse response path is stored in the plugin state (property `irPath`), not as a parameter.

## DSP

All state is double precision. Control rate work (smoothers, tone stack, filter coefficients) is done on a fixed 32-sample grid, so the output does not depend on the host block size (null test against 480-sample, mixed and 8192-sample blocks: below -240 dB). Gains and frequencies are smoothed over about 20 ms.

- Gate: peak opens, RMS closes with 6 dB hysteresis, hold 40 ms, attack 1 ms, release 120 ms.
- Compressor: feed-forward, soft knee in the log domain, attack 6 ms, release 140 ms; the one control moves threshold (-6 to -40 dB) and ratio (2:1 to 6:1) together, with make-up gain. A 20 dB input step gives 6.1 dB at 100 %.
- Wah: band-pass state variable filter, centre 350 Hz to 2.2 kHz (exponential in position), Q 3 to 6. Auto follows an envelope of the input; MIDI uses controller 11 (or 4), keeps the last value, and never writes the parameter.
- Pedals: Boost is a high-passed (85 Hz) gain up to +18 dB with soft saturation; Overdrive clips only the part above 720 Hz and mixes it back with the low part, tone is a low-pass 900 Hz to 8 kHz; Fuzz is a strongly asymmetric clipper with an envelope-dependent bias (starved response), a 1.1 kHz tilt for tone and a 28 Hz high-pass.
- Head: every nonlinearity is an asymmetric tanh tube stage with first-order antiderivative anti-aliasing, grid conduction bias (20 ms), and 2-pole low-pass filters between stages. Per-channel voicing (stage drives, coupling frequencies, master level, level trim) is in `AmpVoicing.h`.
- Tone stack: a passive network (two capacitor/resistor paths, treble potentiometer, bass and mid potentiometers) solved sample by sample with trapezoidal nodal analysis; the 3x3 matrix inverse is refreshed when a knob moves. Component values per channel are in `AmpVoicing.h`. Measured range of each control on Crunch: bass 19.4, mid 12.0, treble 20.8 dB.
- Power stage: push-pull tanh with crossover softness; the sag supply envelope (attack 8 ms, release 120 ms) lowers headroom and gain, presence is a post shelf that shrinks with load.
- Oversampling: JUCE polyphase IIR half-band cascades (2x, 4x, 8x), no dry path. Quality changes are applied through a fade.
- Cabinet: IIR biquads (high-pass, low resonance, body dips, presence peak, three cascaded low-passes for the steep roll-off at 4 to 5.5 kHz). The mic position morphs the presence peak and the low-pass cutoff; the distance adds a low shelf loss and one short floor reflection. File: a background thread decodes the file (any format JUCE reads), sums channels, resamples with a windowed sinc to the host rate, keeps the first 100 ms (no normalisation) and hands it to a `PartitionedConvolver` with 64-sample partitions; the IIR path is delayed by 64 samples so both have the same latency. A missing or unreadable file shows a message and plays Closed 4x12.
- Switching channel, pedal, cabinet or quality: 8 ms fade out, switch while silent, 8 ms warm up, 8 ms fade in. The first settings of a session apply at once.
- Tuner: `ofx::dsp::PitchDetector` on the raw mono input, results shown in the editor.
- Safety: non-finite input is cleaned, a non-finite internal value resets the processor, the output is clamped to +-32.

## Latency

Constant at every setting: 70 samples at 44.1 kHz (1.59 ms) and at 96 kHz (0.73 ms): 6 samples of oversampler (the largest of the three qualities, the others are padded), plus 64 samples of the cabinet. The impulse peak sits within 70 microseconds of this value (the band limits of the head shift it by up to 5 samples at 96 kHz).

## Measured values (test suite)

At 44.1 kHz, cabinet Off, -12 dBFS, 220 Hz, gain 5: THD Clean 1.60 %, Crunch 12.32 %, Lead 33.45 %, Bass 2.30 %. With Closed 4x12 inserted the figures are lower (Clean 0.94, Crunch 7.67, Lead 24.79, Bass 1.36 %), because the cabinet filters the harmonics. Lead at gain 2 / 5 / 8: 30.5 / 33.5 / 35.6 %.
Aliasing, Lead, gain 10, 1245 Hz: 4x -62.5 dBc (strongest line -73.2), 8x -87.6 dBc (-101.8) at 44.1 kHz; at 96 kHz -91.7 and -94.1.
Channels on a synthetic plucked guitar at default settings: output within 0.4 dB of the input and of each other. Idle noise: below -240 dBFS; gate reduces -70 dBFS hiss by 71.7 dB. Cabinets: 10 kHz versus 2 kHz between -45 and -58 dB, every pair differs by at least 3.6 dB. Wah peak follows the position within 2 %. Cost: 4.3 % of one core at 4x (44.1 kHz), 9.3 % at 96 kHz.

## Known limits

- The THD targets are met with the cabinet Off; the Lead target (above 30 %) is not met with the default cabinet in the signal path (24.8 %).
- Aliasing at 4x and 44.1 kHz has a small margin (-62.5 dBc against -60).
- The file impulse response is limited to the first 100 ms and is not normalised, so a loud file is loud.
- Only the first file path is stored; relative paths are not tried.
- MIDI controller values are applied once per block.
- Bypassed Amp passes audio delayed by the latency (the host bypass), not the mono sum.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Amp (`Oamp`)

Catena per amplificatore di chitarra e basso: noise gate, compressore, wah, pedale (boost, overdrive, fuzz), quattro canali di testata (Pulito, Crunch, Solista, Basso) con un controllo di tono passivo, uno stadio di potenza push-pull con cedimento dell'alimentazione (sag), un modello di cassa e microfono (integrato oppure una risposta all'impulso dell'utente) e un accordatore. VST3 (Fx, Distortion), riceve MIDI (wah da controller). Somma mono in ingresso, lo stesso segnale su entrambe le uscite.

## Percorso del segnale

guadagno d'ingresso -> somma mono -> gate -> compressore -> wah -> [sovracampionamento: pedale -> testata: accoppiamento, bright, stadio 1, stadio 2, (Solista: stadio 3), controllo di tono, master, stadio di potenza] -> uscita di potenza (presenza, limiti del trasformatore) -> cassa -> guadagno d'uscita -> L/R.
Con l'accordatore attivo l'ingresso mono grezzo alimenta il rilevatore di altezza e l'uscita e' muta.

## Parametri

| Id | Nome | Intervallo | Predefinito |
|---|---|---|---|
| input | Ingresso | -24..+24 dB | 0 |
| gateOn, gateThreshold | Gate | off/on, -80..-20 dB | off, -60 |
| compOn, compAmount | Compressore | off/on, 0..100 % | off, 40 |
| wahMode | Modo wah | Spento, Pedal, Auto, MIDI | Spento |
| wahPosition | Posizione wah | 0..100 % | 50 |
| wahSens | Sensibilita' wah (Auto) | 0..100 % | 50 |
| pedal | Pedale | Spento, Boost, Overdrive, Fuzz | Spento |
| pedalDrive, pedalTone, pedalLevel | Controlli del pedale | 0..100 %, 0..100 %, -24..+24 dB | 40, 50, 0 |
| channel | Canale | Pulito, Crunch, Solista, Basso | Crunch |
| gain, bass, mid, treble, presence, master | Testata | 0..10 | 5 |
| sag | Cedimento alimentazione | 0..100 % | 30 |
| bright | Bright | off/on | off |
| cabinet | Cassa | Spento, Aperta 1x12, Combo 2x10, Chiusa 4x12, Basso 4x10, File | Chiusa 4x12 |
| micPosition | Posizione mic (dal centro al bordo) | 0..100 % | 35 |
| micDistance | Distanza mic | 0..100 % | 15 |
| quality | Sovracampionamento | 2x, 4x, 8x | 4x |
| tunerOn | Accordatore (muta l'uscita) | off/on | off |
| output | Uscita | -24..+24 dB | 0 |

Gate e compressore sono spenti di default. `tunerOn` non e' salvato nei preset. Il percorso della risposta all'impulso e' salvato nello stato del plugin (proprieta' `irPath`), non come parametro.

## DSP

Tutto lo stato e' in doppia precisione. Il lavoro a frequenza di controllo (smoothing, controllo di tono, coefficienti dei filtri) avviene su una griglia fissa di 32 campioni, quindi l'uscita non dipende dalla dimensione del blocco dell'host (test di nullo contro blocchi da 480, misti e da 8192 campioni: sotto -240 dB). Guadagni e frequenze sono smussati su circa 20 ms.

- Gate: il picco apre, l'RMS chiude con isteresi di 6 dB, hold 40 ms, attacco 1 ms, rilascio 120 ms.
- Compressore: feed-forward, ginocchio morbido nel dominio logaritmico, attacco 6 ms, rilascio 140 ms; l'unico controllo muove insieme soglia (da -6 a -40 dB) e rapporto (da 2:1 a 6:1), con recupero del guadagno. Un salto d'ingresso di 20 dB da' 6,1 dB al 100 %.
- Wah: filtro passa-banda a variabile di stato, centro da 350 Hz a 2,2 kHz (esponenziale con la posizione), Q da 3 a 6. Auto segue un inviluppo dell'ingresso; MIDI usa il controller 11 (o 4), mantiene l'ultimo valore e non scrive mai il parametro.
- Pedali: Boost e' un guadagno con passa-alto a 85 Hz fino a +18 dB con saturazione morbida; Overdrive satura solo la parte sopra 720 Hz e la rimescola con la parte bassa, il tono e' un passa-basso da 900 Hz a 8 kHz; Fuzz e' un limitatore molto asimmetrico con polarizzazione dipendente dall'inviluppo (risposta affamata), un'inclinazione a 1,1 kHz per il tono e un passa-alto a 28 Hz.
- Testata: ogni non linearita' e' uno stadio a valvola con tanh asimmetrico e antialiasing con antiderivata del primo ordine, polarizzazione da conduzione di griglia (20 ms) e filtri passa-basso a 2 poli tra gli stadi. La voce di ogni canale (pilotaggio degli stadi, frequenze di accoppiamento, livello master, correzione di livello) e' in `AmpVoicing.h`.
- Controllo di tono: rete passiva (due percorsi condensatore/resistenza, potenziometro degli acuti, potenziometri di bassi e medi) risolta campione per campione con analisi nodale trapezoidale; l'inversa della matrice 3x3 viene aggiornata quando si muove una manopola. I valori dei componenti per canale sono in `AmpVoicing.h`. Escursione misurata di ogni controllo sul Crunch: bassi 19,4, medi 12,0, acuti 20,8 dB.
- Stadio di potenza: tanh push-pull con morbidezza di crossover; l'inviluppo di alimentazione del sag (attacco 8 ms, rilascio 120 ms) riduce margine e guadagno; la presenza e' uno shelf finale che si riduce con il carico.
- Sovracampionamento: cascate half-band IIR polifase di JUCE (2x, 4x, 8x), nessun percorso dry. Il cambio di qualita' passa da una dissolvenza.
- Cassa: biquad IIR (passa-alto, risonanza bassa, avvallamenti del corpo, picco di presenza, tre passa-basso in cascata per la forte caduta tra 4 e 5,5 kHz). La posizione del mic modifica il picco di presenza e la frequenza dei passa-basso; la distanza aggiunge una perdita sui bassi (shelf) e una breve riflessione del pavimento. File: un thread in background decodifica il file (qualsiasi formato letto da JUCE), somma i canali, ricampiona con sinc finestrata alla frequenza dell'host, tiene i primi 100 ms (senza normalizzazione) e li passa a un `PartitionedConvolver` con partizioni da 64 campioni; il percorso IIR e' ritardato di 64 campioni, cosi' i due hanno la stessa latenza. Un file mancante o illeggibile mostra un messaggio e suona Chiusa 4x12.
- Cambio di canale, pedale, cassa o qualita': 8 ms di dissolvenza in uscita, cambio in silenzio, 8 ms di assestamento, 8 ms di dissolvenza in entrata. Le prime impostazioni di una sessione si applicano subito.
- Accordatore: `ofx::dsp::PitchDetector` sull'ingresso mono grezzo, risultati mostrati nell'editor.
- Sicurezza: l'ingresso non finito viene ripulito, un valore interno non finito azzera il processore, l'uscita e' limitata a +-32.

## Latenza

Costante in ogni impostazione: 70 campioni a 44,1 kHz (1,59 ms) e a 96 kHz (0,73 ms): 6 campioni di sovracampionamento (il maggiore tra le tre qualita', le altre sono allineate con un ritardo), piu' 64 campioni della cassa. Il picco dell'impulso cade entro 70 microsecondi da questo valore (i limiti di banda della testata lo spostano fino a 5 campioni a 96 kHz).

## Valori misurati (suite di test)

A 44,1 kHz, cassa Spenta, -12 dBFS, 220 Hz, gain 5: THD Pulito 1,60 %, Crunch 12,32 %, Solista 33,45 %, Basso 2,30 %. Con la Chiusa 4x12 inserita i valori sono piu' bassi (Pulito 0,94, Crunch 7,67, Solista 24,79, Basso 1,36 %), perche' la cassa filtra le armoniche. Solista a gain 2 / 5 / 8: 30,5 / 33,5 / 35,6 %.
Aliasing, Solista, gain 10, 1245 Hz: 4x -62,5 dBc (riga piu' forte -73,2), 8x -87,6 dBc (-101,8) a 44,1 kHz; a 96 kHz -91,7 e -94,1.
Canali su una chitarra sintetica pizzicata con le impostazioni predefinite: uscita entro 0,4 dB dall'ingresso e tra loro. Rumore a riposo: sotto -240 dBFS; il gate riduce di 71,7 dB un soffio a -70 dBFS. Casse: 10 kHz rispetto a 2 kHz tra -45 e -58 dB, ogni coppia differisce di almeno 3,6 dB. Il picco del wah segue la posizione entro il 2 %. Costo: 4,3 % di un core a 4x (44,1 kHz), 9,3 % a 96 kHz.

## Limiti noti

- Gli obiettivi di THD sono rispettati con la cassa Spenta; quello del Solista (oltre il 30 %) non e' rispettato con la cassa predefinita nel percorso (24,8 %).
- L'aliasing a 4x e 44,1 kHz ha un margine ridotto (-62,5 dBc contro -60).
- La risposta all'impulso da file e' limitata ai primi 100 ms e non e' normalizzata: un file forte suona forte.
- Viene salvato solo il percorso assoluto del file; i percorsi relativi non vengono provati.
- I valori dei controller MIDI sono applicati una volta per blocco.
- Con il bypass l'audio passa ritardato della latenza (bypass dell'host), senza somma mono.

</details>
