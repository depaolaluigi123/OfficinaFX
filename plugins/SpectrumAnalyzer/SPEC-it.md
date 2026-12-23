[English](SPEC.md) | **Italiano**

# Officina Spectrum Analyzer (`Oana`, Fx|Analyzer)

Plugin di analisi trasparente: spettro, posizione stereo e misuratori di livello. Ingresso/uscita stereo con i parametri
`mono` e `bypass` comuni a tutta la suite. Nessuna latenza. DSP originale basato su tecniche pubbliche.

## Percorso audio
L'audio passa invariato bit per bit. Le uniche modifiche: i campioni non finiti diventano 0 e l'interruttore `mono` della
suite somma L e R. Il thread audio misura i livelli e copia l'ingresso in una FIFO senza lock; tutto il lavoro FFT è svolto
dal thread della GUI (timer dell'editor), quindi con l'editor chiuso il costo è minimo.

## Parametri

| ID | Intervallo | Predefinito | Note |
|---|---|---|---|
| `view` | Spettro, Posizione, Misuratori | Spettro | scheda selezionata |
| `bands` | Linea FFT, 1/1 ott, 1/3 ott, 1/6 ott | 1/3 ott | le bande sommano la potenza dei bin e sono disegnate a gradini |
| `detector` | Picco, RMS | RMS | Picco = ultimo frame FFT, RMS = media mobile |
| `weighting` | Lineare, A, C, Inclinazione rosa | Lineare | A e C dalle formule pubbliche IEC 61672; inclinazione rosa = +3 dB/ottava attorno a 1 kHz |
| `source` | Stereo, Sinistro, Destro, Centro, Laterale | Stereo | Stereo disegna L (pieno) e R (attenuato); Centro = (L+R)/2, Laterale = (L-R)/2 |
| `response` | Lenta, Media, Veloce | Media | media 0,93 / 0,8 / 0,5 per frame |
| `resolution` | Bassa, Media, Alta, Massima | Media | FFT 2048 / 4096 / 8192 / 16384, Hann, sovrapposizione 50 % |
| `hold` | bool | off | curva di massimo (senza decadimento); il pulsante Azzera hold la cancella |
| `freeze` | bool | off | ferma l'aggiornamento delle curve disegnate |

## Viste
- Spettro: curva a frequenza logaritmica, 0 dB = sinusoide a fondo scala nel suo bin.
- Posizione: per ogni banda di terzo d'ottava un punto il cui angolo è il bilanciamento sinistra/destra dell'energia e il
  cui raggio è il livello (-80 .. 0 dB); accanto un goniometro e la barra di correlazione.
- Misuratori: picco di campione con hold, RMS a 300 ms, picco reale con sovracampionamento 4x, correlazione (300 ms),
  bilanciamento ricavato dai livelli RMS.

## Preset
Default, Third Octave RTA, Pink Noise Tuning, Fine FFT, Fast Peaks, Mid and Side, Stereo Position, Level Meters.

## Test
Controlli comuni più: passaggio identico bit per bit; bin di picco di una sinusoide a 1 kHz entro +-1 bin a tutte e quattro
le risoluzioni e livello entro il limite di 1,5 dB dello scalloping; analizzatori centro/laterale; correlazione +1 per
canali identici e -1 per canali invertiti (+-0,001); valori di picco, RMS, picco reale e bilanciamento; pesature A/C/rosa
rispetto ai valori pubblicati; bande; posizione stereo -1 per un tono solo a sinistra e 0 per canali identici. Tutti a
44,1 e 96 kHz.
