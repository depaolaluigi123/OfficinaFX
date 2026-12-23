[English](SPEC.md) | **Italiano**

# Officina Analogizer (`Oang`)

Catena master "carattere analogico" governata da una sola manopola Intensity: arrotondamento dolce dei transienti, colore di ordine basso, sollevamento della densità e inclinazione tonale, tutto scalato insieme. Un interruttore attiva e disattiva l'effetto. Con intensità 0 l'effetto è trasparente.

## Parametri

Id in `src/AnalogizerIds.h`.

- `active`: on/off [on]. Off è un null esatto (percorso dry ritardato della latenza).
- `intensity`: 0..100 % [50], passo 1. Scala ogni stadio della catena (tabella sotto). Il 15 % è circa il suono della precedente catena fissa; il 100 % è decisamente colorato.
- Più `mono` e il `bypass` dell'host.
- Meter (non parametri): picchi di ingresso L/R, picchi di uscita L/R e due LED di attività (CH1/CH2) che si accendono quando l'effetto modifica quel canale di più di 0.1 dB nelle ultime ~20 ms.
- Preset: Default (50 %), Subtle (15 %), Strong (75 %), Extreme (100 %).

## Quantità

Ogni quantità è una funzione lineare a tratti di i = intensity / 100 con ancore a i = 0, 0.15, 0.5 e 1 (`tuning::kTable` e `tuning::amountsFor` in `src/AnalogizerEngine.h`).

| Quantità | 0 % | 15 % | 50 % | 100 % |
|---|---|---|---|---|
| Riduzione di guadagno massima (dB) | 0 | 1.5 | 3 | 5 |
| Zona morta, rapporto veloce/lento (dB) | 5 | 5 | 3.75 | 2.5 |
| Sollevamento densità (dB) | 0 | 0.8 | 2 | 3.5 |
| Centro densità (dBFS) | -32 | -32 | -29 | -26 |
| Larghezza densità (dB) | 2.5 | 2.5 | 3.5 | 5 |
| Saturatore q (termine di 2° ordine) | 0 | 0.0239 | 0.08 | 0.24 |
| Saturatore k (inverso della morbidezza) | 0 | 1/3 | 1/2 | 1/1.2 |
| Bell di presenza 6.5 kHz, Q 0.6 (dB) | 0 | 0 | +1.0 | +2.0 |
| Shelf alto 14 kHz (dB) | 0 | -0.4 | -1.5 | -2.5 |
| Bell 100 Hz, Q 0.7 (dB) | 0 | +0.3 | +0.8 | +1.5 |
| Trim in uscita (dB) | 0 | +0.11 | 0 | 0 |

I trim al 50 % e al 100 % sono provvisori, da tarare con il test di loudness.

## DSP

1. Arrotondamento dei transienti: doppio inviluppo (0.3 ms veloce / 15 ms lento), collegato in stereo, riduzione di guadagno morbida fino al massimo indicato, che inizia oltre la zona morta sul rapporto veloce/lento; la riduzione raggiunge il massimo su circa 6 dB.
2. Colore: saturatore morbido asimmetrico sovracampionato 4x, seguito da un blocco DC. Con k = max(k, 1e-3), t = clamp(q/k, 0, 0.9), b = atanh(t): y = (tanh(k x + b) - t) / (k (1 - t^2)). Pendenza unitaria in 0, monotono e limitato per qualsiasi ingresso; il termine quadratico è negativo (stesse armoniche). Con intensità 0 la formula è esclusa (y = x).
3. Densità: sollevamento del dettaglio a basso livello dipendente dal livello, con quantità, centro e larghezza indicati; torna in 25 ms, scende in 1 ms quando il livello sale; collegato in stereo.
4. Tono: shelf alto a 14 kHz, bell a 100 Hz, bell di presenza a 6.5 kHz.
5. Trim in uscita.
6. Sotto il 2 % di intensità il percorso wet sfuma nel dry ritardato, così con intensità 0 si ha un null esatto rispetto all'ingresso ritardato.

Smorzamento dell'intensità: un polo di circa 30 ms. Finché il valore smorzato si muove, il blocco dell'host è elaborato a pezzi di al massimo 32 campioni attraverso tutti e tre i passaggi, e quantità e coefficienti dei filtri sono aggiornati a ogni pezzo (gli stati dei filtri non vengono mai azzerati, quindi niente click). Quando è entro 1e-4 dal bersaglio vi si aggancia e l'intero blocco è elaborato in una volta. Dopo `prepare` o `reset` la prima chiamata si aggancia al valore del parametro (nessuna rampa da un valore vecchio).

## Latenza

Latenza del sovracampionatore (FIR a fase lineare, 4x), comunicata all'host. Il percorso dry è ritardato della stessa quantità.

## Test

Eseguiti a 44.1 e 96 kHz (`tests/analogizer_tests.cpp`):

- Off annulla (differenza massima < 1e-6); intensità 0 con interruttore acceso è trasparente (differenza < 1e-4 del picco, LED spenti).
- Rumore rosa a -18 dBFS mantiene la loudness entro 0.5 LU a 15, 50 e 100 %.
- THD di 1 kHz a -12 dBFS: 0.3 % al 15 %, 1.0 % al 50 %, 3.0 % al 100 % (ognuno entro il 25 % relativo), seconda armonica oltre il doppio della terza; la THD cresce in modo monotono su 0, 15, 30, 50, 75, 100 %.
- Riduzione del picco di un burst di batteria al 100 % maggiore che al 15 %, e tra 1 e 4.5 dB al 50 %.
- Sollevamento a basso livello di una sinusoide a 1 kHz a -55 dBFS rispetto a intensità 0: 0.8, 2 e 3.5 dB a 15, 50 e 100 % (tolleranza 0.5 dB).
- Tono al 50 % rispetto a 1 kHz: 100 Hz +0.3..+1.3 dB, 6.5 kHz +0.3..+1.3 dB, 18 kHz -2.2..-0.6 dB.
- Salti di intensità 0 -> 100 -> 0 su una sinusoide a 200 Hz senza click; un'intensità in movimento resta liscia con dimensioni di blocco irregolari.
- Uscita identica (null < -100 dB) con blocchi da 64 e 512 a intensità stabile.
- Uscita limitata (|y| < 16) al 100 %; i LED restano sotto 0.1 dB quando c'è silenzio o l'effetto è spento, si accendono quando è attivo e seguono ogni canale in modo indipendente.
- Fuzz, round trip dello stato, mono, bypass, latenza, traduzioni, testo dei parametri, preset, rendering dell'editor.

## Limiti noti

- Le sessioni salvate prima del controllo Intensity si aprono al 50 % e suonano più colorate della vecchia catena fissa; impostare il 15 % (preset Subtle) per un suono simile al precedente.
- I LED mostrano la variazione su una finestra di 20 ms, quindi eventi molto brevi possono non accenderli.
- L'effetto non è tarato per materiale molto sotto -40 dBFS o sopra 0 dBFS.
- La latenza è maggiore rispetto al precedente sovracampionamento 2x.

Testi GUI inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.
