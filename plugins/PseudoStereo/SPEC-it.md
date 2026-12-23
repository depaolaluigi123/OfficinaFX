[English](SPEC.md) | **Italiano**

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
