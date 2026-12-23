[English](SPEC.md) | **Italiano**

# Officina Proportional EQ (`Oprq`, Fx|EQ)

Equalizzatore a scatti in stile console il cui Q segue la quantità di enfasi o taglio ("Q proporzionale"): le piccole
correzioni sono larghe e delicate, quelle grandi diventano strette e mirate. Tre disposizioni condividono gli stessi controlli.

## Disposizioni (`layout`)
| Disposizione | Bande (dal basso all'alto) | Passi di frequenza |
|---|---|---|
| 3 bande | basso (shelf o picco), medio a picco, alto (shelf o picco) | basso 50, 100, 200, 300, 400 Hz; medio 0,4, 0,8, 1,5, 3, 5, 8, 12 kHz; alto 7, 10, 12,5, 15, 20 kHz |
| 4 bande | basso (shelf/picco), medio-basso, medio-alto, alto (shelf/picco) | basso 30, 40, 50, 100, 200, 300, 400 Hz; medio-basso 75, 150, 180, 240, 500, 700, 1000 Hz; medio-alto 0,8, 1,5, 3, 5, 8, 10, 12,5 kHz; alto 5, 7, 10, 12,5, 15, 20 kHz |
| 10 bande | grafico a ottave: 31, 63, 125, 250, 500 Hz, 1, 2, 4, 8, 16 kHz | fisse |

Le frequenze sono indici di una lista (parametri host `lf3Freq`, `mf3Freq`, ... passo 1, mostrati come frequenza).
I guadagni sono di +-12 dB; con `stepped` attivo scattano di 2 dB, altrimenti sono continui.

## Q proporzionale
Q = 0,5 fino a +-2 dB, poi cresce linearmente con |guadagno| fino a 2,5 a +-12 dB (campane). Gli shelf usano una versione
più dolce (da 0,5 a 1,0) e le bande grafiche usano da 0,9 a 2,5 perché le ottave vicine non si impastino.

## Altri controlli
`bandLimit` (3 e 4 bande: passa-alto a 50 Hz e passa-basso a 15 kHz, 12 dB/ott), `polarity`, `analog`
(0-100 %, saturazione leggera dipendente dal livello dopo l'EQ), `outGain` (+-18 dB), `inOn` (EQ inserito/escluso, con dissolvenza),
più `mono` e `bypass` host comuni a tutta la suite.

## Note DSP
* Ogni banda è un biquad progettato dal suo prototipo analogico. Sotto circa 1/16 della frequenza di campionamento si usa la
  trasformata bilineare con pre-warping; sopra, il biquad (poli e numeratore) è adattato al modulo logaritmico del prototipo
  tra 20 Hz e 0,45 fs, così campane e shelf non si "schiacciano" vicino a Nyquist (entro 0,5 dB fino a 0,9 x Nyquist
  a 44,1 e 96 kHz; verificato dai test).
* I cambi di parametro scorrono (circa 12 ms) per evitare click con i controlli a scatti. Le bande senza guadagno non costano CPU.
* `analog` usa un saturatore morbido con anti-aliasing per antiderivata di primo ordine (latenza zero) invece del sovracampionamento.
* Stato in doppia precisione, protezione dai denormali, uscita limitata, latenza zero.

## Preset di fabbrica
Default, Air Lift, Warm Low End, Vocal Presence, Drum Punch, Smile Curve, Mid Focus.
