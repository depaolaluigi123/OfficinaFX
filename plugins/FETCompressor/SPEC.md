<details open>
<summary><b>EN English</b></summary>

# Officina FET Compressor (`Ofet`)

Fast field-effect-transistor style peak compressor with an oversampled saturation stage.

## Parameters

- `input` -inf...+40 dB (drive into the fixed -10 dBFS threshold; -60 dB is the minimum and means -inf), `output` -inf...+20 dB, `attack` 1...7 (800 us ... 20 us, 7 = fastest), `release` 1...7 (1100 ms ... 50 ms).
- `ratio` (4, 8, 12, 20, All: All over-compresses, the reduction curve keeps rising 6 % faster than the input beyond the threshold, and adds 2nd/3rd harmonics), `compOff` (no gain reduction: the signal only goes through the coloured amplifier), `revision` (Clean | Dirty: Dirty adds odd-harmonic saturation and a 20 % faster release).
- `analog` 0...100 % (saturation amount and hiss up to -100 dBFS), `mix` (parallel, dry delayed by the oversampler latency), `meter` (GR | Out, GUI only).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Peak detector with instant rise, program-dependent release (shorter after brief reductions), 2 dB knee. The asymmetric saturation (biased tanh with DC removal, slope 1 at the origin) runs at twice the sample rate with a linear-phase half-band oversampler; the plugin reports its latency (the dry path of `mix` and the host bypass are compensated).
- Deviations: the input/output controls stop at -60 dB (shown as -inf) instead of reaching real minus infinity. The detector is feed-forward with feedback-style ballistics (a true feedback loop at 20:1 with a 20 microsecond attack is not stable in discrete time), so the static ratios are exactly the selected ones.

## GUI

Two segmented ladders (selected meter and input level), compressor and colour sections; brick-red accent.

## Tests

Attack 7 reaches 90 % of the reduction in under 0.5 ms (5 kHz burst, latency compensated); ratio All reduces more than 20:1 at +10 dB over the threshold; static ratios 4 and 12; compOff gives no reduction; compOff still colours; input at minimum silences the wet path; mix 0 = delayed dry; scale endpoints; latency matches the impulse; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina FET Compressor (`Ofet`)

Compressore di picco veloce in stile transistor ad effetto di campo, con stadio di saturazione sovracampionato.

## Parametri

- `input` -inf...+40 dB (spinta verso la soglia fissa di -10 dBFS; -60 dB e' il minimo e vale -inf), `output` -inf...+20 dB, `attack` 1...7 (800 us ... 20 us, 7 = piu' rapido), `release` 1...7 (1100 ms ... 50 ms).
- `ratio` (4, 8, 12, 20, All: All sovracomprime, la curva di riduzione continua a salire il 6 % piu' in fretta dell'ingresso oltre la soglia, e aggiunge armoniche 2a/3a), `compOff` (nessuna riduzione: il segnale passa solo dall'amplificatore colorato), `revision` (Clean | Dirty: Dirty aggiunge saturazione con armoniche dispari e un rilascio piu' rapido del 20 %).
- `analog` 0...100 % (quantita' di saturazione e fruscio fino a -100 dBFS), `mix` (parallelo, dry ritardato della latenza del sovracampionatore), `meter` (GR | Out, solo GUI).

Tutti i plugin della suite hanno anche `mono` e il `bypass` dell'host. I nomi dei parametri sono in inglese; i testi della GUI sono in inglese/italiano.

## Note di implementazione

- Rilevatore di picco con salita istantanea, rilascio dipendente dal programma (piu' breve dopo brevi riduzioni), knee da 2 dB. La saturazione asimmetrica (tanh con polarizzazione e rimozione della continua, pendenza 1 nell'origine) lavora al doppio della frequenza di campionamento con un sovracampionatore half-band a fase lineare; il plugin comunica la propria latenza (il percorso dry di `mix` e il bypass dell'host sono compensati).
- Differenze: i controlli input/output si fermano a -60 dB (mostrato come -inf) invece di arrivare al vero meno infinito. Il rilevatore e' feed-forward con balistica in stile feedback (un vero anello di feedback a 20:1 con attacco di 20 microsecondi non e' stabile a tempo discreto), quindi i rapporti statici sono esattamente quelli selezionati.

## GUI

Due scale segmentate (indicatore scelto e livello d'ingresso), sezioni compressore e colore; accento rosso mattone.

## Test

Attacco 7: raggiunge il 90 % della riduzione in meno di 0,5 ms (burst a 5 kHz, latenza compensata); il rapporto All riduce piu' di 20:1 a +10 dB sopra la soglia; rapporti statici 4 e 12; compOff non da' riduzione; compOff colora comunque; ingresso al minimo azzera il percorso wet; mix 0 = dry ritardato; estremi delle scale; la latenza corrisponde all'impulso; piu' i controlli generici. Girano a 44,1 e 96 kHz.

Licenza: GPLv3. Tutto il codice e' originale e scritto con tecniche pubbliche.

</details>
