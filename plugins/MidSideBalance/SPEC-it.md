[English](SPEC.md) | **Italiano**

# Officina Mid Side Balance (`Ocen`, Fx|Spatial)

Processore centro/laterali con divisione in frequenza e instradamento dei transienti. Ingresso/uscita stereo,
`mono` e `bypass` comuni. Nessuna latenza. DSP originale da tecniche pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `center` | -inf (<= -99,9 dB) .. +12 dB | 0 | guadagno del centro (M = (L+R)/2) |
| `sides` | -inf .. +12 dB | 0 | guadagno dei laterali (S = (L-R)/2) |
| `low` | -100 .. +100 % | 0 | -100: bassi solo al centro (laterali bassi tolti); +100: i bassi del centro seguono il guadagno dei laterali |
| `high` | -100 .. +100 % | 0 | idem per gli alti |
| `punch` | 0 .. 100 % | 0 | transienti al centro, sostegno ai laterali |
| `crossoverLow` / `crossoverHigh` | 40 .. 600 Hz / 1 .. 16 kHz | 150 / 5000 | Linkwitz-Riley 4 ordine, 3 bande su centro e laterali (alto >= 1,5 x basso) |
| `masterGain` | -24 .. +24 dB | 0 | |

## Comportamento

- Bande: il guadagno della banda bassa e `gc(1-t)+gs*t` sul centro e `gs(1+t)` sul laterale con `t = low/100` (t > 0
  per il centro, t < 0 per il laterale, altrimenti il guadagno semplice); la banda alta uguale. Con `low` e `high` a 0
  il percorso a bande esce in dissolvenza (10 ms): le impostazioni di default sono un null esatto e `center` -inf da
  silenzio esatto con un segnale mono.
- Punch: quantita di transiente `t` = (veloce - lento) / veloce di un livello smussato (veloce: attacco 0,5 ms, lento:
  25 ms, rilascio 10 ms per entrambi). Il guadagno dei laterali e moltiplicato per `1 - punch * t`; quello del centro
  per `1 - 0,5 * punch * (1 - t)`.
- Uscita limitata a +/-30 dBFS. Editor: tutti i controlli e una barra di correlazione.

## Test (44,1 e 96 kHz)

Default nullo (< -110 dB); `center` -inf toglie un segnale mono (>= 60 dB, in pratica esatto); `sides` -inf da
L == R; `low` -100 toglie il laterale a 50 Hz (>= 35 dB, teoria -38,2 dB) e lascia il centro; `low` +100 con `sides`
-inf toglie il mono a 50 Hz (>= 35 dB); punch 100 da -6,02 dB al centro e 0 dB sui laterali su un tono stabile
(+/- 0,3 dB) e toglie >= 6 dB di laterale nei primi 5 ms di una raffica di rumore; guadagno master; controlli comuni.
