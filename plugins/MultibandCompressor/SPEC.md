<details open>
<summary><b>EN English</b></summary>

# Officina Multiband Compressor (`Omlt`)

Multiband compressor/expander with optional linear-phase crossover and floating dynamic-EQ bands.

**Structure**: 2–6 crossover bands (`bands` 2…6, default 4) + 2 floating dynamic bands (`dyn1`, `dyn2`).
Crossover `xoverMode`: Minimum phase (LR4, `Crossover` from ofx_dsp) | Linear phase (FIR; latency reported).

**Global parameters**: `bands`, `xoverMode`, `xover1..xover5` (20 Hz…20 kHz, log; defaults 120, 600, 2500,
7000, 14000; always kept ascending with ≥ 1/3 octave spacing), `knee` (0…24 dB, 6), `releaseMode`
(Manual | Auto: program-dependent release as in Compressor Gate), `character` (Clean | Smooth: Smooth adds a
gentle 2nd-order lowpass on the gain signal at 200 Hz to avoid distortion of low bands), `scSource`
(Internal | External), `lookahead` (0…10 ms, 0), `outGain` (−24…+24 dB), `mix` (0…100 %).

**Per band k (1…6)**: `thrK` (−80…0 dB, −20), `rangeK` (−24…+24 dB, 0; negative = maximum downward
gain reduction above threshold (compression); positive = maximum upward gain for signal above threshold
(upward expansion); the band's ratio is derived as in the "range" model: gain change = clamp((level−thr)·(1/ratioK − 1)...) — implement: `ratioK` (1…20, 3) plus `rangeK` as the limit of gain change, sign selects
compress/expand), `attackK` (0.1…500 ms, 10), `releaseK` (5…5000 ms, 150), `gainK` (−24…+24 dB, 0),
`soloK`, `bypassK`, `muteK`, `scK` (Wide | Band: detector listens to the full sidechain or only to its band).

**Floating dynamic bands (dyn1, dyn2)**: `dynOn`, `dynFreq` (20…20k), `dynQ` (0.3…10), `dynThr`, `dynRange`
(−24…+24), `dynAttack`, `dynRelease`, `dynGain` (static gain), `dynSolo`. Implemented as a peaking filter whose
gain is static gain + dynamic gain driven by a band-pass detector on the sidechain at the same frequency/Q.

**DSP**: split → per-band detector (peak follower) → gain computer → ballistics → band gain → sum.
Crossover sums must be flat: with all bands at 0 dB gain and no gain reduction the output equals the input
(minimum-phase: magnitude flat ±0.05 dB; linear-phase: delayed copy, null < −80 dB).

**GUI**: top: crossover/response display with band regions, draggable crossover handles, per-band gain-reduction
overlay; bottom: `BandStrip` columns (threshold, range, ratio, attack, release, gain, solo/bypass/mute);
right: global section. Floating dynamic bands shown as draggable nodes on the display.

**Tests**: flat sum (both modes, 2–6 bands); band compression: −10 dBFS sine at 1 kHz in band 2,
thr −20, ratio 4 → band output −17.5 ±0.5 dB while a 100 Hz tone in band 1 is unchanged (±0.2 dB);
expansion sign: positive range increases level of a tone above threshold; solo isolates band (other-band
tone attenuated > 40 dB); latency reported = actual delay in linear-phase mode.

## Implementation notes

- Crossover: minimum phase uses the Linkwitz-Riley 4th-order `Crossover` from ofx_dsp; linear phase uses `LinearPhaseCrossover` (odd tap count about 2047 at 44.1 kHz, scaled with the sample rate, partition 512). Latency = (taps - 1) / 2 + 512 samples (1535 at 44.1 kHz), plus the look-ahead; it is reported to the host and updated when `xoverMode` or `lookahead` change.
- FIR kernels are redesigned by a small worker thread (polling every 10 ms), never on the audio thread. After moving a crossover in linear-phase mode the new kernels take over within a few tens of milliseconds. Bands above the active count are folded into the last active band.
- Crossover frequencies are made ascending with at least 1/3 octave spacing and capped below Nyquist.
- Detector: peak follower with hold (hold time follows the band's low edge) and 10 ms decay, fed by the band (`scK` = Band) or by the wide-band peak (Wide). External sidechain is used when `scSource` = External and the sidechain bus is connected.
- Gain computer: soft-knee compressor curve. `rangeK` < 0: ratio `ratioK`, reduction limited to |range|. `rangeK` = 0: compression without a limit (24 dB safety). `rangeK` > 0: upward expansion; the gain is the mirrored compressor curve, limited to +range. Attack/release in the dB domain; Auto release lengthens the release up to 4x while a band keeps reducing for about one second. Smooth adds a 200 Hz 2nd-order low-pass on the gain signal.
- In linear-phase mode the gains are delayed by the FIR latency so they stay aligned with the audio; the look-ahead delays the audio by up to 10 ms in front of the detector.
- Solo plays only the soloed bands (dynamic-band solo outputs the band-pass of that band); bypass removes the band's dynamics and gain; mute silences the band.
- Dynamic bands: band-pass detector at `dynFreq`/`dynQ`, fixed ratio 4:1, same range convention as the bands, driving a peaking filter (updated every 8 samples) whose gain is `dynGain` + dynamic gain.
- Meters: 16 meter slots are available; input/output peaks, per-band and per-dynamic-band gain change use 12 of them.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Multiband Compressor (`Omlt`)

Compressore/espansore multibanda con crossover opzionale a fase lineare e bande dinamiche mobili (EQ dinamico). 2-6 bande (`bands`, default 4) piu 2 bande dinamiche. Parametri, id e codici sono identici alla sezione inglese di questo documento (`SPEC.md`).

I parametri sono elencati nella sezione inglese; tutti i testi dell'interfaccia sono disponibili in inglese e in italiano.

## Note di implementazione

- Crossover: la fase minima usa il `Crossover` Linkwitz-Riley del quarto ordine di ofx_dsp; la fase lineare usa `LinearPhaseCrossover` (numero di tap dispari, circa 2047 a 44,1 kHz, scalato con la frequenza di campionamento, partizione 512). Latenza = (tap - 1) / 2 + 512 campioni (1535 a 44,1 kHz) piu il look-ahead; viene comunicata all'host e aggiornata quando cambiano `xoverMode` o `lookahead`.
- I kernel FIR sono ridisegnati da un piccolo thread di lavoro (controllo ogni 10 ms), mai sul thread audio. Dopo aver spostato un crossover in fase lineare, i nuovi kernel subentrano entro poche decine di millisecondi. Le bande oltre il numero attivo vengono sommate all'ultima banda attiva.
- Le frequenze di crossover sono rese crescenti con almeno 1/3 di ottava di distanza e limitate sotto Nyquist.
- Rilevatore: inseguitore di picco con hold (il tempo dipende dal limite inferiore della banda) e decadimento di 10 ms, alimentato dalla banda (`scK` = Band) o dal picco a banda larga (Wide). Il sidechain esterno e usato con `scSource` = External quando il bus sidechain e collegato.
- Calcolo del guadagno: curva di compressore con soft knee. `rangeK` < 0: rapporto `ratioK`, riduzione limitata a |range|. `rangeK` = 0: compressione senza limite (sicurezza a 24 dB). `rangeK` > 0: espansione verso l'alto; il guadagno e la curva speculare, limitata a +range. Attacco/rilascio nel dominio dB; il rilascio Auto si allunga fino a 4 volte se la banda riduce per circa un secondo. Smooth aggiunge un passa-basso del secondo ordine a 200 Hz sul segnale di guadagno.
- In fase lineare i guadagni sono ritardati della latenza FIR per restare allineati all'audio; il look-ahead ritarda l'audio fino a 10 ms davanti al rilevatore.
- Solo riproduce solo le bande in solo (il solo di una banda dinamica emette il passa-banda della banda); bypass elimina dinamica e guadagno della banda; mute la silenzia.
- Bande dinamiche: rilevatore passa-banda a `dynFreq`/`dynQ`, rapporto fisso 4:1, stessa convenzione di range delle bande, che pilota un filtro peaking (aggiornato ogni 8 campioni) il cui guadagno e `dynGain` + guadagno dinamico.
- Meter: sono disponibili 16 slot; picchi di ingresso/uscita e riduzioni delle bande ne usano 12.

Licenza: GPLv3. Tutto il codice e originale ed e scritto a partire da tecniche pubbliche.

</details>
