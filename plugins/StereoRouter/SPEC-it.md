[English](SPEC.md) | **Italiano**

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
