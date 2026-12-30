<details open>
<summary><b>EN English</b></summary>

# Officina Frequency Shifter (`Ofsh`)

A frequency shifter (single sideband modulation) and a ring modulator in one plugin. The shifter moves every partial by the same number of Hz, so harmonic sounds become inharmonic: slow shifts give phasing and barber-pole effects, large shifts give metallic or "falling" colours. A delay with shifted feedback turns it into an endlessly rising or falling echo.

## Parameters

Ids in `src/FreqShiftIds.h`. Defaults in brackets.

- `mode`: Shift / Ring [Shift].
- `frequency` -5000..+5000 Hz [50]: shift in Shift mode (positive = up, negative = down), carrier frequency `|f|` in Ring mode. The knob is skewed: `f = sign * 5000 * |2n - 1|^3`, n = 0..1 (the middle of the knob is 0 Hz, three quarters is 625 Hz).
- `fine` -10..+10 Hz [0]: added to `frequency`.
- `spread` 0..100 % [0]: the left channel uses `f`, the right channel `f * (1 - 2 * spread)`; at 50 % the right channel is not shifted, at 100 % it is shifted the opposite way.
- `feedback` 0..95 % [0], `delayTime` 0..500 ms [0], `sync` on/off [off], `division` [1/8]: the shifted output goes back to the input through a delay. With `sync` on the delay is a note value (1/32 .. 1/1, straight, dotted or triplet) at the host tempo (120 bpm without a host), at most 2 s.
- `lfoRate` 0.01..20 Hz, logarithmic [0.5], `lfoDepth` 0..1000 Hz, skewed [0]: a sine LFO that adds up to `depth` Hz to the shift.
- `waveform`: Sine / Triangle / Square [Sine], the Ring carrier. Not used in Shift mode.
- `mix` 0..100 % [100], `outGain` -24..+24 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input L/R, output L/R.

## DSP

Per channel: sanitise (NaN/Inf to 0), mono sum when `mono` is on (`(L+R)/2`, processed once and copied), then everything between the input and the mix runs at twice the sampling rate (`ofx::dsp::AlignedOversampler`, one stage, state in double precision).

**Shifter.** A pair of all-pass chains in `z^-2` (14 sections, the second chain with one more sample of delay) whose outputs differ by 90 degrees. The coefficients are computed in `prepare` from an elliptic half-band design with a transition width of 30 Hz (`tr = 2 * 15 Hz / fs2`), turned by a quarter of the sampling rate so that the poles lie on the real axis. With the in-phase output `I` and the quadrature output `Q`, the output is `I cos(phi) - Q sin(phi)`; `phi` is a double precision accumulator wrapped to 0..2 pi, so a negative frequency selects the other sideband. At `f = 0` the output is the first chain only: a pure all-pass.

**Ring modulator.** The input times a carrier of frequency `|f|`, amplitude 1. Triangle and square are aligned with the sine (peak at 90 degrees, rising zero crossing at 0) and band-limited with a 4-point polyBLAMP / polyBLEP at the 2x rate. With a sine carrier a sine input gives two sidebands at -6 dB each.

**Frequency control.** `frequency + fine` is smoothed linearly over 20 ms; the LFO times its (smoothed) depth is added afterwards; then the spread is applied. Mode changes and waveform changes cross-fade over 20 ms and 10 ms; both algorithms run all the time so their states are always valid.

**Feedback.** Shifter output -> delay (at the 2x rate, Hermite interpolation, at least one sample of the 2x domain in the loop) -> DC blocker (10 Hz) -> soft saturation (identity up to -6 dBFS, smooth knee, ceiling 0.8) -> gain (`feedback`, at most 0.95) -> added to the input of the shifter. Delay changes glide over 100 ms (the echoes bend in pitch while it moves). Each pass through the loop shifts by `f` once more, so the repeats climb or fall in steps of `f`. In Ring mode each pass applies the carrier again.

**Mix and output.** `out = (dry * (1 - mix) + wet * mix) * gain`, both smoothed over 20 ms. The dry signal is read from a ring buffer delayed by the latency, so at `mix = 0` the plugin is an exact (bit for bit) copy of the delayed input. The output is clamped to +-32.

## Latency

Constant in both modes: the latency of the half-band oversampler (49 samples at 44.1 kHz and 96 kHz, queried at prepare time), reported with `setLatencySamples`. The dry path is delayed by exactly the same number of samples. The phase delay of the all-pass pair (large near 15 Hz, a few samples above 1 kHz) is part of the effect and is not compensated.

## GUI

Base size 680 x 380, accent lilac (#B58BD6). Left panel SHIFT: Shift/Ring selector, the big Frequency knob, Fine and Spread. Top centre: a schematic line spectrum (not an FFT) with three input partials and where the shifter or ring modulator puts them, including the feedback repeats; with `spread` above 0 the right channel is drawn mirrored below the left one. Panels MOTION (LFO rate and depth, carrier waveform), FEEDBACK (amount, delay time, sync, division) and OUTPUT (input and output meters, mix, output gain). English and Italian texts. Double click on Frequency or Fine sets 0 Hz (the parameter default of Frequency is 50 Hz, used by the host).

## Tests

Run at 44.1 and 96 kHz (`tests/freqshift_tests.cpp`), measured values are printed. Generic: fuzz, state, mono (also in Ring mode), bypass, latency, translations, parameter text, presets, editor. Specific: the Hilbert pair (unwanted sideband below -60 dB from 30 Hz to 18 kHz at 2x of the test rate and at 88.2 and 192 kHz, phase error, magnitude); +100 Hz on 50 Hz, 200 Hz, 1, 5 and 12 kHz (frequency within 0.1 Hz, opposite sideband below -50 dB, gain 0 +-0.2 dB); negative shift with fine; the frequency range; spread 100 % (opposite directions) and 50 %; Ring sine (two sidebands at -6 dB, carrier below -80 dB); square carrier at 4 kHz (everything that a perfect square would not produce below -55 dB re the strongest sideband); carrier peaks; mix 0 bit exact against the delayed input (Ring, feedback, LFO and spread on); `f = 0` flat within 0.2 dB from 30 Hz to 18 kHz; feedback 95 % with 10 s of full-scale noise below +12 dBFS and decaying afterwards (delay 0 and 37 ms); echo time of the free delay and of the synced one; LFO sweep; no click on jumps of frequency, mode, waveform, delay, mix and spread; independence from the block size (null below -120 dB).

## Known limits

- The shifter is not linear phase: below about 100 Hz the all-pass pair delays the signal by tens of milliseconds, which is audible on transients of bass material when the mix is below 100 %. Image rejection is -60 dB at 30 Hz and better than -68 dB from 70 Hz upwards (at 44.1 kHz; -60 dB at 30 Hz at 96 kHz); below 15 Hz there is no 90 degree relation.
- Shifted components that go below 0 Hz come back mirrored, and those above the Nyquist frequency of the host rate are removed by the half-band filter of the oversampler.
- The synced delay is limited to 2 s; the free one to 500 ms.
- Ring modulation with a sine carrier at 0 Hz gives silence or a constant, as any ring modulator does.
- With feedback close to 95 % the level can build up to about +10 dBFS on loud broadband material; the saturation keeps it bounded.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Frequency Shifter (`Ofsh`)

Un frequency shifter (modulazione a banda laterale singola) e un ring modulator in un solo plugin. Il shifter sposta tutte le componenti dello stesso numero di Hz: i suoni armonici diventano inarmonici. Spostamenti lenti danno phasing ed effetti "barber pole", spostamenti grandi danno timbri metallici o "in caduta". Un ritardo con feedback traslato lo trasforma in un'eco che sale o scende all'infinito.

## Parametri

Gli id sono in `src/FreqShiftIds.h`. Tra parentesi i valori predefiniti.

- `mode`: Shift / Ring [Shift].
- `frequency` da -5000 a +5000 Hz [50]: spostamento in modo Shift (positivo = verso l'acuto, negativo = verso il grave), frequenza `|f|` della portante in modo Ring. La manopola e' non lineare: `f = segno * 5000 * |2n - 1|^3`, n = 0..1 (a meta' corsa 0 Hz, a tre quarti 625 Hz).
- `fine` da -10 a +10 Hz [0]: si somma a `frequency`.
- `spread` 0..100 % [0]: il canale sinistro usa `f`, il destro `f * (1 - 2 * spread)`; al 50 % il canale destro non e' traslato, al 100 % e' traslato in senso opposto.
- `feedback` 0..95 % [0], `delayTime` 0..500 ms [0], `sync` acceso/spento [spento], `division` [1/8]: l'uscita traslata torna all'ingresso attraverso un ritardo. Con `sync` acceso il ritardo e' un valore di nota (da 1/32 a 1/1, normale, puntato o in terzina) al tempo dell'host (120 bpm senza host), al massimo 2 s.
- `lfoRate` 0,01..20 Hz, logaritmico [0,5], `lfoDepth` 0..1000 Hz, non lineare [0]: un LFO sinusoidale che aggiunge fino a `depth` Hz allo spostamento.
- `waveform`: Sine / Triangle / Square [Sine], la portante del Ring. Non e' usata in modo Shift.
- `mix` 0..100 % [100], `outGain` da -24 a +24 dB [0].
- Piu' `mono` e il `bypass` dell'host. Indicatori (non sono parametri): ingresso S/D, uscita S/D.

## DSP

Per ogni canale: pulizia dell'ingresso (NaN/Inf a 0), somma mono se `mono` e' attivo (`(L+R)/2`, elaborata una volta e copiata), poi tutto cio' che sta tra ingresso e mix gira al doppio della frequenza di campionamento (`ofx::dsp::AlignedOversampler`, uno stadio, stato in doppia precisione).

**Shifter.** Una coppia di catene passa-tutto in `z^-2` (14 sezioni, la seconda catena con un campione di ritardo in piu') le cui uscite differiscono di 90 gradi. I coefficienti sono calcolati in `prepare` da un progetto ellittico half-band con banda di transizione di 30 Hz (`tr = 2 * 15 Hz / fs2`), ruotato di un quarto della frequenza di campionamento, in modo che i poli stiano sull'asse reale. Con l'uscita in fase `I` e quella in quadratura `Q` il risultato e' `I cos(phi) - Q sin(phi)`; `phi` e' un accumulatore in doppia precisione riportato a 0..2 pi, quindi una frequenza negativa sceglie l'altra banda laterale. A `f = 0` l'uscita e' la sola prima catena: un passa-tutto puro.

**Ring modulator.** L'ingresso per una portante di frequenza `|f|` e ampiezza 1. Triangolare e quadra sono allineate alla sinusoide (picco a 90 gradi, passaggio per lo zero in salita a 0) e limitate in banda con polyBLAMP / polyBLEP a 4 punti al doppio della frequenza. Con portante sinusoidale un ingresso sinusoidale produce due bande laterali a -6 dB ciascuna.

**Controllo della frequenza.** `frequency + fine` e' smussata linearmente in 20 ms; poi si aggiunge l'LFO per la sua profondita' (smussata); infine si applica lo spread. I cambi di modo e di forma d'onda sfumano in 20 ms e 10 ms; i due algoritmi girano sempre, cosi' i loro stati sono sempre validi.

**Feedback.** Uscita dello shifter -> ritardo (al doppio della frequenza, interpolazione Hermite, almeno un campione del dominio 2x nel giro) -> filtro DC (10 Hz) -> saturazione morbida (identita' fino a -6 dBFS, ginocchio morbido, tetto 0,8) -> guadagno (`feedback`, al massimo 0,95) -> somma all'ingresso dello shifter. I cambi del ritardo scorrono in 100 ms (le ripetizioni cambiano intonazione mentre si muove). Ogni giro del feedback sposta di altri `f`: le ripetizioni salgono o scendono a gradini di `f`. In modo Ring a ogni giro si applica di nuovo la portante.

**Mix e uscita.** `out = (dry * (1 - mix) + wet * mix) * gain`, entrambi smussati in 20 ms. Il segnale dry viene letto da un buffer circolare ritardato della latenza: a `mix = 0` il plugin e' una copia esatta (bit per bit) dell'ingresso ritardato. L'uscita e' limitata a +-32.

## Latenza

Costante in entrambi i modi: la latenza dell'oversampler half-band (49 campioni a 44,1 e 96 kHz, letta in fase di prepare), comunicata con `setLatencySamples`. Il percorso dry e' ritardato esattamente dello stesso numero di campioni. Il ritardo di fase della coppia passa-tutto (grande vicino a 15 Hz, pochi campioni sopra 1 kHz) fa parte dell'effetto e non viene compensato.

## Interfaccia

Dimensione base 680 x 380, colore d'accento lilla (#B58BD6). Pannello a sinistra TRASLAZIONE: selettore Shift/Ring, la grande manopola Frequenza, Ritocco e Apertura. In alto al centro: uno spettro a righe schematico (non e' una FFT) con tre componenti d'ingresso e il punto in cui le porta lo shifter o il ring modulator, comprese le ripetizioni del feedback; con `spread` maggiore di 0 il canale destro e' disegnato specchiato sotto il sinistro. Pannelli MOVIMENTO (velocita' e profondita' dell'LFO, forma d'onda della portante), FEEDBACK (quantita', ritardo, sync, divisione) e USCITA (indicatori di ingresso e uscita, mix, guadagno di uscita). Testi in inglese e italiano. Il doppio clic su Frequenza o Ritocco imposta 0 Hz (il valore predefinito del parametro Frequenza e' 50 Hz, usato dall'host).

## Test

Eseguiti a 44,1 e 96 kHz (`tests/freqshift_tests.cpp`), i valori misurati vengono stampati. Generici: fuzz, stato, mono (anche in modo Ring), bypass, latenza, traduzioni, testo dei parametri, preset, editor. Specifici: la coppia di Hilbert (banda laterale indesiderata sotto -60 dB da 30 Hz a 18 kHz al doppio della frequenza di prova e a 88,2 e 192 kHz, errore di fase, modulo); +100 Hz su 50 Hz, 200 Hz, 1, 5 e 12 kHz (frequenza entro 0,1 Hz, banda opposta sotto -50 dB, guadagno 0 +-0,2 dB); spostamento negativo con fine; la scala della frequenza; spread 100 % (direzioni opposte) e 50 %; Ring sinusoidale (due bande a -6 dB, portante sotto -80 dB); portante quadra a 4 kHz (tutto cio' che una quadra perfetta non produrrebbe sotto -55 dB rispetto alla banda piu' forte); picchi delle portanti; mix 0 identico bit per bit all'ingresso ritardato (con Ring, feedback, LFO e spread attivi); `f = 0` piatto entro 0,2 dB da 30 Hz a 18 kHz; feedback 95 % con 10 s di rumore a fondo scala sotto +12 dBFS e in decadimento dopo (ritardo 0 e 37 ms); tempo dell'eco del ritardo libero e di quello sincronizzato; escursione dell'LFO; nessun click nei salti di frequenza, modo, forma d'onda, ritardo, mix e spread; indipendenza dalla dimensione del blocco (differenza sotto -120 dB).

## Limiti noti

- Lo shifter non e' a fase lineare: sotto i 100 Hz circa la coppia passa-tutto ritarda il segnale di decine di millisecondi, e questo si sente sui transienti del basso quando il mix e' sotto 100 %. La reiezione dell'immagine e' -60 dB a 30 Hz e migliore di -68 dB da 70 Hz in su (a 44,1 kHz; -60 dB a 30 Hz a 96 kHz); sotto 15 Hz non c'e' relazione di 90 gradi.
- Le componenti traslate sotto 0 Hz tornano specchiate; quelle sopra la frequenza di Nyquist dell'host sono eliminate dal filtro half-band dell'oversampler.
- Il ritardo sincronizzato e' limitato a 2 s, quello libero a 500 ms.
- Un ring modulator con portante sinusoidale a 0 Hz da' silenzio o un valore costante, come ogni ring modulator.
- Con il feedback vicino al 95 % il livello puo' arrivare a circa +10 dBFS su materiale forte a banda larga; la saturazione lo mantiene limitato.

Testi dell'interfaccia in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
