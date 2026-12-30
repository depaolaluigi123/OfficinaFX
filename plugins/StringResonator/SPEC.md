<details open>
<summary><b>EN English</b></summary>

# Officina String Resonator (`Orsn`)

Six tuned feedback delay lines that make any sound ring like strings (Strings) or like coloured combs (Comb). VST3 category Fx Filter, MIDI input, latency 0.

## Parameters

Ids in `src/StringResonatorIds.h`. Defaults in brackets.

- `mode`: Strings / Comb [Strings].
- `chord`: Custom / Unison / Octaves / Fifths / Major / Minor / Sus4 / Major 7 / Minor 7 / Dominant 7 [Fifths]. `root` 24..72 (MIDI note, shown as a note name, A4 = 440 Hz) [45 = A2]. The chord gives the six voices their offsets from the root (clamped to notes 12..108).
- `note1..6` 24..96 [45, 52, 57, 61, 64, 69]: used only with chord Custom (and MIDI off).
- `level1..6` -60..0 dB [0, -2, -3, -4, -5, -6]; -60 is Off (the voice does not run). `pan1..6` -100..100 % [-20, 20, -50, 50, -80, 80].
- `midi` [off]: the held notes replace the chord.
- `decay` 0.05..20 s, logarithmic [2]: time for the fundamental to lose 60 dB. `brightness` 0..100 % [60]. `detune` 0..50 cents [4]. `polarity` Positive / Negative. `lowCut` 20..1000 Hz on the wet signal [60]. `mix` 0..100 % [40]. `outGain` -24..+12 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input and output L/R, level of each string.

## DSP

Per voice and channel: a delay line in a feedback loop with a first-order all-pass (fractional delay), a one-pole low-pass (unity gain at DC) and a signed loop gain. The total loop delay at the pitch f0 (integer part + all-pass phase delay + low-pass phase delay, both computed exactly at f0) is fs/f0, so the pitch is exact by construction. Positive: loop of one period. Negative: loop of half a period with inverted sign: same pitch, only odd harmonics.

Loop gain: the fundamental loses 60 dB in `decay` seconds (`g * |LP(f0)| = 10^(-3 * loopSeconds / decay)`), and `g * max|LP|` never exceeds 0.99998. The brightness sets the cutoff of the low-pass (2 kHz..18 kHz, geometric). If that cutoff would make the requested decay unreachable (g above the limit), the cutoff is raised just enough: the decay time is honoured first, the brightness second. Therefore at high pitches and long decays the brightness knob has less effect. At decay times where even an open loop cannot reach the target (f0 above about 10 kHz at 20 s) the limit 0.99998 applies and the decay is shorter than requested.

Input gain `sqrt(1 - gEff^2)` keeps the wet level comparable for every decay. Inside the loop a soft clip is transparent up to +-2.0 (+6 dBFS) and bounded by +-4.0. Wet sum is scaled by 0.5, then low cut (2nd order, 12 dB/oct), then mix and output gain; output clamp +-32. Non-finite input is cleaned; a non-finite output resets the DSP and gives silence for that block.

Strings: the input goes through an excitation filter (high-pass 60 Hz, low-pass 8 kHz). Comb: raw input, brighter loop (brightness mapped to the upper half of its range), decay limited to 2 s. Switching the mode cross-fades the excitation and smooths decay and brightness (20 ms): no click.

Detune: voice offsets in the fixed pattern -1, +1, -0.6, +0.6, -0.3, +0.3 times `detune` cents (symmetric, deterministic). Pan is a constant-power balance (centre = unity on both sides); with `mono` the pan is ignored (L = R).

Note changes (chord, root, notes, MIDI): the pitch glides with a time constant of 7.5 ms (about 30 ms to settle). Control values are updated every 16 samples on an absolute sample grid, so the result does not depend on the block size. Changing `polarity` fades the wet signal out (10 ms), swaps the loops (clearing them: the ring is lost) and fades back in.

MIDI: the held notes go to the six voices (a new note takes a free voice, then the oldest released one, then the oldest held one). After a release the voice keeps its pitch and its input gate closes (5 ms): the string rings out with its decay time. Events are applied with sample accuracy. With MIDI on and no note ever received the chord is used. Voices without a note are silent.

## Latency

0 samples. Dry and wet are not delayed.

## GUI

780 x 430, accent #D4B45A. Six animated strings (vibration follows each voice level, note names on top); a click selects a string and shows its note, level and pan knobs. Chord, root, MIDI and mode in the Tuning panel; polarity and the global knobs in the Sound panel; IN/OUT meters. The note knobs are dimmed when the chord is not Custom or MIDI is on (the root is dimmed when the chord is Custom or MIDI is on). English and Italian texts.

## Tests

Run at 44.1 and 96 kHz (`tests/stringresonator_tests.cpp`); values are printed. Pitch within +-2 cents from 55 to 880 Hz at brightness 10, 50, 100, both polarities (phase advance); T60 of the fundamental within 10 % for 0.2, 1, 5 s at brightness 100 and 60, 110..880 Hz; Negative: even harmonics at least 30 dB under odd ones; MIDI 60/64/67 ring at their pitch, also after release; mix 0 exact null; decay 20 s with full-scale noise for 10 s bounded (both modes); no clicks on chord, root, mode, polarity and decay changes (derived threshold: step after the change at most 1.5 times the larger of the steps before it and in the settled state); block size independence (null below -100 dB); exact loop delay; generic checks (fuzz, state, mono, bypass, latency, translations, parameter text, presets, editor); CPU printed.

## Known limits

- Decay is honoured before brightness (see DSP); the 0.99998 loop gain limit applies for very high pitches with very long decays.
- A polarity change clears the strings.
- MIDI notes outside 12..108 are clamped; sustain pedal and velocity are ignored.
- Strings are tuned to equal temperament, A4 = 440 Hz; there is no tuning control.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina String Resonator (`Orsn`)

Sei linee di ritardo a retroazione intonate che fanno risuonare qualsiasi suono come corde (Corde) o come pettini colorati (Pettine). Categoria VST3 Fx Filter, ingresso MIDI, latenza 0.

## Parametri

Id in `src/StringResonatorIds.h`. Valori predefiniti tra parentesi.

- `mode`: Corde / Pettine [Corde].
- `chord`: Libero / Unisono / Ottave / Quinte / Maggiore / Minore / Sus4 / Maggiore 7 / Minore 7 / Dominante 7 [Quinte]. `root` 24..72 (nota MIDI, mostrata come nome, La4 = 440 Hz) [45 = A2]. L'accordo assegna alle sei voci gli intervalli dalla base (limitati alle note 12..108).
- `note1..6` 24..96 [45, 52, 57, 61, 64, 69]: usate solo con accordo Libero (e MIDI spento).
- `level1..6` da -60 a 0 dB [0, -2, -3, -4, -5, -6]; -60 e' Off (la voce non gira). `pan1..6` da -100 a 100 % [-20, 20, -50, 50, -80, 80].
- `midi` [spento]: le note tenute sostituiscono l'accordo.
- `decay` 0,05..20 s, logaritmico [2]: tempo in cui la fondamentale perde 60 dB. `brightness` 0..100 % [60]. `detune` 0..50 cent [4]. `polarity` Positiva / Negativa. `lowCut` 20..1000 Hz sul segnale trattato [60]. `mix` 0..100 % [40]. `outGain` da -24 a +12 dB [0].
- Piu' `mono` e il `bypass` dell'host. Indicatori (non parametri): ingresso e uscita L/R, livello di ogni corda.

## DSP

Per voce e canale: una linea di ritardo in un anello di retroazione con un all-pass del primo ordine (ritardo frazionario), un passa-basso a un polo (guadagno unitario in continua) e un guadagno d'anello con segno. Il ritardo totale dell'anello alla frequenza f0 (parte intera + ritardo di fase dell'all-pass + ritardo di fase del passa-basso, entrambi calcolati esattamente a f0) e' fs/f0: l'intonazione e' esatta per costruzione. Positiva: anello di un periodo. Negativa: anello di mezzo periodo con segno invertito: stessa altezza, solo armoniche dispari.

Guadagno d'anello: la fondamentale perde 60 dB in `decay` secondi (`g * |LP(f0)| = 10^(-3 * secondiAnello / decay)`) e `g * max|LP|` non supera mai 0,99998. La brillantezza fissa la frequenza di taglio del passa-basso (2 kHz..18 kHz, scala geometrica). Se quel taglio rendesse irraggiungibile la durata richiesta (g oltre il limite), il taglio viene alzato quanto basta: prima viene rispettata la durata, poi la brillantezza. Quindi con note acute e durate lunghe la manopola di brillantezza ha meno effetto. Dove nemmeno un anello aperto raggiunge il valore (f0 oltre circa 10 kHz a 20 s) vale il limite 0,99998 e la durata e' piu' breve di quella richiesta.

Il guadagno d'ingresso `sqrt(1 - gEff^2)` mantiene confrontabile il livello del segnale trattato per ogni durata. Nell'anello un soft clip e' trasparente fino a +-2,0 (+6 dBFS) e limitato a +-4,0. La somma e' scalata per 0,5, poi taglio bassi (2o ordine, 12 dB/ott), poi mix e guadagno d'uscita; limite d'uscita +-32. L'ingresso non finito viene ripulito; un'uscita non finita azzera il DSP e da' silenzio per quel blocco.

Corde: l'ingresso passa da un filtro di eccitazione (passa-alto 60 Hz, passa-basso 8 kHz). Pettine: ingresso grezzo, anello piu' brillante (brillantezza mappata sulla meta' alta della corsa), durata limitata a 2 s. Il cambio di modo sfuma l'eccitazione e smorza durata e brillantezza (20 ms): nessun click.

Scordatura: scostamenti delle voci nello schema fisso -1, +1, -0,6, +0,6, -0,3, +0,3 per `detune` cent (simmetrico, deterministico). Il pan e' un bilanciamento a potenza costante (centro = guadagno unitario su entrambi i lati); con `mono` il pan e' ignorato (L = R).

Cambi di nota (accordo, base, note, MIDI): l'altezza scivola con costante di tempo 7,5 ms (circa 30 ms per assestarsi). I controlli si aggiornano ogni 16 campioni su una griglia assoluta, quindi il risultato non dipende dalla dimensione del blocco. Cambiando `polarity` il segnale trattato scende (10 ms), gli anelli vengono scambiati (e azzerati: la risonanza in corso si perde) e il segnale risale.

MIDI: le note tenute vanno alle sei voci (una nota nuova prende una voce libera, poi la piu' vecchia rilasciata, poi la piu' vecchia tenuta). Dopo il rilascio la voce mantiene l'altezza e il suo ingresso si chiude (5 ms): la corda si spegne con il suo tempo di durata. Gli eventi sono applicati al campione. Con MIDI acceso e nessuna nota ricevuta si usa l'accordo. Le voci senza nota sono mute.

## Latenza

0 campioni. Segnale diretto e trattato non sono ritardati.

## Interfaccia

780 x 430, colore #D4B45A. Sei corde animate (la vibrazione segue il livello di ogni voce, nomi delle note in alto); un clic seleziona una corda e mostra le sue manopole di nota, livello e pan. Accordo, base, MIDI e modo nel pannello Intonazione; polarita' e manopole globali nel pannello Suono; indicatori IN/OUT. Le manopole delle note sono attenuate se l'accordo non e' Libero o il MIDI e' acceso (la base e' attenuata se l'accordo e' Libero o il MIDI e' acceso). Testi in inglese e italiano.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/stringresonator_tests.cpp`); i valori sono stampati. Intonazione entro +-2 cent da 55 a 880 Hz con brillantezza 10, 50, 100, entrambe le polarita' (avanzamento di fase); T60 della fondamentale entro il 10 % per 0,2, 1, 5 s con brillantezza 100 e 60, 110..880 Hz; Negativa: armoniche pari almeno 30 dB sotto le dispari; note MIDI 60/64/67 all'altezza giusta, anche dopo il rilascio; mix 0 e' un annullamento esatto; durata 20 s con rumore a fondo scala per 10 s limitata (entrambi i modi); nessun click nei cambi di accordo, base, modo, polarita' e durata (soglia derivata: salto dopo il cambio al massimo 1,5 volte il maggiore tra i salti prima e a regime); indipendenza dal blocco (annullamento sotto -100 dB); ritardo d'anello esatto; controlli generici (fuzz, stato, mono, bypass, latenza, traduzioni, testo dei parametri, preset, editor); CPU stampata.

## Limiti noti

- La durata ha la precedenza sulla brillantezza (vedi DSP); il limite 0,99998 vale per note molto acute con durate molto lunghe.
- Un cambio di polarita' azzera le corde.
- Le note MIDI fuori da 12..108 sono limitate; pedale di sustain e velocity sono ignorati.
- Le corde sono intonate al temperamento equabile, La4 = 440 Hz; non c'e' controllo dell'accordatura.

Testi dell'interfaccia in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
