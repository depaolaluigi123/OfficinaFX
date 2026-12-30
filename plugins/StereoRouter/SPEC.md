<details open>
<summary><b>EN English</b></summary>

# Officina Stereo Router (`Osrt`, Fx|Spatial)

Channel router: choose how much of the left input goes to the left and right outputs, and the same for the right
input. Stereo in/out, with the suite-wide `mono` and `bypass` parameters. No latency. Original DSP.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `leftToLeft` | 0 .. 100 % | 100 | left input to left output |
| `leftToRight` | 0 .. 100 % | 0 | left input to right output |
| `rightToLeft` | 0 .. 100 % | 0 | right input to left output |
| `rightToRight` | 0 .. 100 % | 100 | right input to right output |
| `outGain` | -24 .. +12 dB | 0 | output trim |
| `invertLeft`, `invertRight` | bool | off | polarity of the left / right output, after the gain and the mono fold |

## Behaviour

- Linear amplitude (percent / 100): `outL = L * LL + R * RL`, `outR = L * LR + R * RR`, then the output gain.
  Levels add in amplitude, so 100 % on two paths into the same output can exceed full scale.
- The polarity switches glide through zero over 20 ms, so switching them does not click.
- The four levels and the gain are smoothed over 20 ms (one-pole, per sample); at start-up they snap to their values.
- Non-finite input is read as 0; the output is limited to +/-32 (about +30 dBFS).
- Mono: the input is summed to mono first and the output is centred ((outL + outR) / 2), whatever the routing.
- Defaults (100, 0, 0, 100, 0 dB) leave every sample unchanged.
- Editor (640 x 330): sliders (not knobs) in the panels "Left input", "Right input" and "Output", plus IN and OUT meters.
  Right click on a slider types the value, double click restores the default, Ctrl+drag is fine.

## Factory presets

Default; Swap Channels (0, 100, 100, 0); Mono (50 each); Gentle Crossfeed (85, 15, 15, 85); Headphone Crossfeed
(70, 30, 30, 70); Left To Both (100, 100, 0, 0); Right To Both (0, 0, 100, 100); Right Leans Left (100, 0, 30, 70).

## Tests (44.1 and 96 kHz)

Default is an exact null; each of the four paths alone carries the right input to the right output at the right
level (different sines on L and R); swap; 30 % is -10.46 dB; 50 % on all paths gives (L+R)/2; output gain; +/-32
limit; no clicks when levels or gain jump; latency 0; the shared checks (fuzz, state, mono also with asymmetric
routing, bypass, latency, translations, parameter text, presets, editor).

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Stereo Router (`Osrt`, Fx|Spatial)

Router dei canali: sceglie quanto dell'ingresso sinistro va alle uscite sinistra e destra, e lo stesso per
l'ingresso destro. Ingresso/uscita stereo, con i parametri comuni `mono` e `bypass`. Nessuna latenza. DSP originale.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `leftToLeft` | 0 .. 100 % | 100 | ingresso sinistro verso uscita sinistra |
| `leftToRight` | 0 .. 100 % | 0 | ingresso sinistro verso uscita destra |
| `rightToLeft` | 0 .. 100 % | 0 | ingresso destro verso uscita sinistra |
| `rightToRight` | 0 .. 100 % | 100 | ingresso destro verso uscita destra |
| `outGain` | -24 .. +12 dB | 0 | trim di uscita |
| `invertLeft`, `invertRight` | bool | off | polarità dell'uscita sinistra / destra, dopo il guadagno e il mono |

## Comportamento

- Ampiezza lineare (percentuale / 100): `outL = L * LL + R * RL`, `outR = L * LR + R * RR`, poi il guadagno di uscita.
  I livelli si sommano in ampiezza, quindi 100 % su due percorsi verso la stessa uscita puo superare il fondo scala.
- Gli inversori di polarità passano per lo zero in 20 ms, quindi azionarli non fa click.
- I quattro livelli e il guadagno sono smussati su 20 ms (un polo, per campione); all'avvio vengono impostati
  direttamente.
- L'ingresso non finito vale 0; l'uscita e limitata a +/-32 (circa +30 dBFS).
- Mono: l'ingresso viene sommato in mono e l'uscita e centrata ((outL + outR) / 2), qualunque sia l'instradamento.
- I default (100, 0, 0, 100, 0 dB) non cambiano alcun campione.
- Editor (640 x 330): slider (non knob) nei pannelli "Ingresso sinistro", "Ingresso destro" e "Uscita", piu i
  misuratori IN e OUT. Clic destro su uno slider per scrivere il valore, doppio clic per il default, Ctrl+trascinamento
  per la regolazione fine.

## Preset di fabbrica

Default; Swap Channels (0, 100, 100, 0); Mono (50 ovunque); Gentle Crossfeed (85, 15, 15, 85); Headphone Crossfeed
(70, 30, 30, 70); Left To Both (100, 100, 0, 0); Right To Both (0, 0, 100, 100); Right Leans Left (100, 0, 30, 70).

## Test (44,1 e 96 kHz)

Default nullo esatto; ognuno dei quattro percorsi da solo porta l'ingresso giusto sull'uscita giusta al livello
giusto (sinusoidi diverse su S e D); scambio; 30 % = -10,46 dB; 50 % su tutti i percorsi da (L+R)/2; guadagno di
uscita; limite a +/-32; nessun click quando livelli o guadagno saltano; latenza 0; i controlli comuni (fuzz, stato,
mono anche con instradamento asimmetrico, bypass, latenza, traduzioni, testo parametri, preset, editor).

</details>
