[English](SPEC.md) | **Italiano**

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
