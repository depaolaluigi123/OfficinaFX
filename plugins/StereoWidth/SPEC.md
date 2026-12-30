<details open>
<summary><b>EN English</b></summary>

# Officina Stereo Width (`Oste`, Fx|Spatial)

Stereo image tool: M/S matrix, width, rotation, asymmetry, low-band width, multiband Haas spreader and bass mono in one
plugin. Stereo in/out, with the suite-wide `mono` and `bypass` parameters. No latency. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `inputFormat`, `outputFormat` | L/R, M/S | L/R | M/S in: channel 1 = mid, channel 2 = side (M=(L+R)/2, S=(L-R)/2) |
| `mode` | Width, Low width, Haas spread | Width | enables the low-band width or the spreader stage |
| `gain` | -24 .. +24 dB | 0 | input trim |
| `width` | 0 .. 300 % | 100 | scales the side signal |
| `rotation` | -45 .. +45 deg | 0 | rotates the mid/side vector |
| `asymmetry` | -100 .. +100 % | 0 | adds `a * mid` to the side, then scales by 1/(1+abs(a)): moves the centre, side content unchanged |
| `swapLR`, `invL`, `invR` | bool | off | applied after the input gain (invert first, then swap) |
| `midGain`, `sideGain` | -50 .. +50 dB | 0 | |
| `midMute`, `sideMute` | bool | off | silence the mid or the side completely (gain 0, smoothed like the gain) |
| `shuffle` | 0 .. 300 % | 100 | side below `shuffleFreq` scaled by this (100 = neutral); Low width mode |
| `shuffleFreq` | 100 .. 1000 Hz | 400 | 2nd-order Butterworth split |
| `bassTrim` | -6 .. +6 dB | 0 | mid level below `shuffleFreq`, compensates the shuffle |
| `spreadLow/Mid/High` | 0 .. 100 % | 50 | Haas spread amount per band (split at 250 Hz and 2.5 kHz, 4th-order LR) |
| `mix` | 0 .. 100 % | 0 | Haas spread amount; only active in Haas spread mode |
| `monoBelow` | Off (0), 20 .. 300 Hz | Off | side high-passed (8th-order Butterworth) |

## Behaviour

- Order: input decode, gain, invert, swap, mid/side split, mid/side gain and width, low-band width (mode), Haas spread (mode),
  asymmetry, rotation, bass mono, output encode, safety bound at +/-30 dBFS, mono.
- Haas spread: the mid signal is split into three bands; each band feeds 16 decorrelated taps between 1 and 30 ms
  (golden-ratio spaced), alternate taps add with opposite signs to the side only. The mid signal is never changed,
  so the mono sum is preserved.
- Editor: goniometer, correlation bar and a measured width readout (side/mid amplitude ratio of the output).

## Tests (44.1 and 96 kHz)

Default is a null (< -110 dB); width 0 gives L == R; M/S encode then decode is a null; `monoBelow` 150 Hz removes
60 Hz side content (>= 40 dB, theory -63.7 dB) and keeps 1 kHz; shuffle 200 % gives +6 dB side at 50 Hz and 0 dB at
5 kHz (+/- 0.1 dB); Haas spread keeps (L+R)/2 within -80 dB and gives L/R correlation < 0.9; mid mute leaves only the side (L == -R) and side mute gives L == R; side gain -50 dB lowers the side by 50 dB (+/- 0.1 dB); rotation and asymmetry
move the centre; swap/invert; the shared checks (fuzz, state, mono, bypass, translations, parameter text, presets, editor).

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Stereo Width (`Oste`, Fx|Spatial)

Strumento per l'immagine stereo: matrice M/S, larghezza, rotazione, asimmetria, low-band width, spreader Haas multibanda e
bassi in mono in un solo plugin. Ingresso/uscita stereo, con i parametri comuni `mono` e `bypass`. Nessuna latenza.
DSP originale da tecniche pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `inputFormat`, `outputFormat` | S/D (L/R), C/L (M/S) | L/R | in M/S: canale 1 = centro, canale 2 = laterale (M=(L+R)/2, S=(L-R)/2) |
| `mode` | Width, Low width, Haas spread | Width | attiva lo low-band width o lo spreader |
| `gain` | -24 .. +24 dB | 0 | trim di ingresso |
| `width` | 0 .. 300 % | 100 | scala il segnale laterale |
| `rotation` | -45 .. +45 gradi | 0 | ruota il vettore centro/laterale |
| `asymmetry` | -100 .. +100 % | 0 | aggiunge `a * centro` al laterale, poi scala per 1/(1+abs(a)): sposta il centro senza toccare il laterale |
| `swapLR`, `invL`, `invR` | bool | off | dopo il guadagno (prima inverte, poi scambia) |
| `midGain`, `sideGain` | -50 .. +50 dB | 0 | |
| `midMute`, `sideMute` | bool | off | azzerano del tutto il centro o il laterale (guadagno 0, con lo stesso smoothing del guadagno) |
| `shuffle` | 0 .. 300 % | 100 | laterale sotto `shuffleFreq` scalato (100 = neutro); modo Low width |
| `shuffleFreq` | 100 .. 1000 Hz | 400 | divisione Butterworth del 2 ordine |
| `bassTrim` | -6 .. +6 dB | 0 | livello del centro sotto `shuffleFreq`, compensa lo shuffle |
| `spreadLow/Mid/High` | 0 .. 100 % | 50 | quantita di spread Haas per banda (tagli a 250 Hz e 2,5 kHz, LR 4 ordine) |
| `mix` | 0 .. 100 % | 0 | quantita di spread Haas; attivo solo nel modo Haas spread |
| `monoBelow` | Off (0), 20 .. 300 Hz | Off | laterale filtrato passa-alto (Butterworth 8 ordine) |

## Comportamento

- Ordine: decodifica in ingresso, guadagno, inversione, scambio, separazione centro/laterale, guadagni e larghezza,
  low-band width (modo), spread Haas (modo), asimmetria, rotazione, bassi mono, codifica in uscita, limite di sicurezza a
  +/-30 dBFS, mono.
- Spread Haas: il centro e diviso in tre bande; ogni banda alimenta 16 ritardi decorrelati tra 1 e 30 ms
  (distribuiti con rapporto aureo); i ritardi alterni si sommano con segno opposto solo al laterale. Il centro non
  cambia mai, quindi la somma mono e conservata.
- Editor: goniometro, barra di correlazione e lettura della larghezza misurata (rapporto di ampiezza laterale/centro
  in uscita).

## Test (44,1 e 96 kHz)

Default nullo (< -110 dB); width 0 da L == R; codifica e decodifica M/S nulle; `monoBelow` 150 Hz toglie il
laterale a 60 Hz (>= 40 dB, teoria -63,7 dB) e lascia 1 kHz; shuffle 200 % da +6 dB di laterale a 50 Hz e 0 dB a
5 kHz (+/- 0,1 dB); lo spread Haas conserva (L+R)/2 entro -80 dB e da correlazione L/R < 0,9; muto del centro lascia solo il laterale (L == -R) e muto del laterale da L == R; side gain -50 dB abbassa il laterale di 50 dB (+/- 0,1 dB); rotazione e asimmetria
spostano il centro; scambio/inversione; i controlli comuni (fuzz, stato, mono, bypass, traduzioni, testo parametri,
preset, editor).

</details>
