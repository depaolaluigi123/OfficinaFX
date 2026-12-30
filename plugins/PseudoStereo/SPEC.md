<details open>
<summary><b>EN English</b></summary>

# Officina Pseudo Stereo (`Opst`, Fx|Spatial)

Mono-to-stereo synthesis that stays mono compatible: the input is summed to mono `x` and the output is
`L = x + S`, `R = x - S`, so `(L+R)/2 = x` (before rotation) whatever the synthesised side signal `S` is. Stereo in/out,
suite-wide `mono` and `bypass`. No latency. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `mode` | Comb, Band split, Comb + band split | Comb | how `S` is built |
| `spread` | 0 .. 100 % | 50 | gain of `S` |
| `density` | 2 .. 16 | 6 | number of comb fingers (Comb, and the comb layer of Comb + band split) |
| `centerFreq` | 100 .. 2000 Hz (log) | 500 | first comb peak (delay `D = 1/(2 f)`); split frequency in Band split / Comb + band split |
| `sweeps` | 0 .. 100 % | 0 | slow (0.25 Hz) modulation of the comb delay, up to +/-0.3 octave |
| `lfSpread` | 0 .. 100 % | 30 | keeps lows centred: removes a 300 Hz low-pass of `S` (2nd order) |
| `shape` | 0 .. 100 % | 50 | Band split: 0 = steep 4th-order Linkwitz-Riley split, 100 = gentle 2nd-order Butterworth |
| `delay` | 0 .. 30 ms | 8 | Comb + band split: the highs of `S` arrive this much later |
| `xFeed` | 0 .. 100 % | 0 | Comb + band split: amount of the comb layer added to the split |
| `width` | 0 .. 200 % | 100 | scales `S` (after spread) |
| `rotation` | -45 .. +45 deg | 0 | rotates the mid/side vector (breaks exact mono sum) |
| `invL`, `invR`, `swapLR` | bool | off | output stage |
| `inGain` | -24 .. +12 dB | 0 | |
| `tweak` | 0 .. 100 % | 50 | fine variation: scales the comb delay by up to +/-1/4 octave (50 = none) |

## Behaviour

- Comb: `S = norm * sum_{n<density} (-0.85)^n x(t - n D)` with linear-interpolated fractional delay; `norm` gives
  `S` the power of `x` for white input. Complementary peaks and notches in L and R.
- Band split: `S = LP(x) - HP(x)`: lows to one side, highs to the other. Comb + band split adds the `delay` to the highs.
- Editor: all controls and a correlation bar.

## Tests (44.1 and 96 kHz)

`(L+R)/2` equals the input within -80 dB in all three modes (spread 100, sweeps and cross-feed active);
L/R correlation of noise at spread 100 is below 0.9; spread 0 is dual mono; Band split sends 100 Hz mostly left and 5 kHz
mostly right (> 6 dB, theory 10.5 dB); low-frequency protection lowers 40 Hz side by more than 12 dB (theory 14.5 dB);
rotation, inversion; shared checks.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Pseudo Stereo (`Opst`, Fx|Spatial)

Sintesi stereo da un segnale mono, compatibile col mono: l'ingresso e sommato in mono `x` e l'uscita e
`L = x + S`, `R = x - S`, quindi `(L+R)/2 = x` (senza rotazione) qualunque sia il laterale sintetizzato `S`.
Ingresso/uscita stereo, `mono` e `bypass` comuni. Nessuna latenza. DSP originale da tecniche pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `mode` | Comb, Band split, Comb + band split | Comb | come si costruisce `S` |
| `spread` | 0 .. 100 % | 50 | guadagno di `S` |
| `density` | 2 .. 16 | 6 | numero di dita del pettine (Comb e strato a pettine di Comb + band split) |
| `centerFreq` | 100 .. 2000 Hz (log) | 500 | primo picco del pettine (ritardo `D = 1/(2 f)`); frequenza di taglio in Band split / Comb + band split |
| `sweeps` | 0 .. 100 % | 0 | modulazione lenta (0,25 Hz) del ritardo del pettine, fino a +/-0,3 ottave |
| `lfSpread` | 0 .. 100 % | 30 | bassi al centro: sottrae da `S` un passa-basso a 300 Hz (2 ordine) |
| `shape` | 0 .. 100 % | 50 | Band split: 0 = taglio ripido Linkwitz-Riley 4 ordine, 100 = Butterworth 2 ordine dolce |
| `delay` | 0 .. 30 ms | 8 | Comb + band split: gli alti di `S` arrivano in ritardo di questo valore |
| `xFeed` | 0 .. 100 % | 0 | Comb + band split: quantita di strato a pettine sommata allo split |
| `width` | 0 .. 200 % | 100 | scala `S` (dopo lo spread) |
| `rotation` | -45 .. +45 gradi | 0 | ruota il vettore centro/laterale (rompe la somma mono esatta) |
| `invL`, `invR`, `swapLR` | bool | off | stadio di uscita |
| `inGain` | -24 .. +12 dB | 0 | |
| `tweak` | 0 .. 100 % | 50 | variazione fine: scala il ritardo del pettine fino a +/-1/4 di ottava (50 = nessuna) |

## Comportamento

- Comb: `S = norm * somma_{n<density} (-0,85)^n x(t - n D)` con ritardo frazionario interpolato; `norm` da a `S` la
  potenza di `x` per un ingresso bianco. Picchi e buchi complementari in L e R.
- Band split: `S = LP(x) - HP(x)`: bassi da una parte, alti dall'altra. Comb + band split aggiunge `delay` agli alti.
- Editor: tutti i controlli e una barra di correlazione.

## Test (44,1 e 96 kHz)

`(L+R)/2` uguale all'ingresso entro -80 dB nei tre modi (spread 100, sweeps e cross-feed attivi); correlazione L/R
del rumore a spread 100 sotto 0,9; spread 0 e doppio mono; Band split manda 100 Hz soprattutto a sinistra e 5 kHz soprattutto
a destra (> 6 dB, teoria 10,5 dB); la protezione dei bassi riduce il laterale a 40 Hz di oltre 12 dB (teoria 14,5 dB);
rotazione, inversione; controlli comuni.

</details>
