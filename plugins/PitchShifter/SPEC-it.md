[English](SPEC.md) | **Italiano**

# Officina Pitch Shifter (`Opit`, Fx|Pitch Shift)

Pitch shifter con fino a 6 voci di armonia, con controllo della formante. Stereo, con `mono` (ingresso sommato, uscita
identica sui due canali) e `bypass` (bypass dell'host, ritardato della latenza dichiarata) comuni a tutta la suite.
DSP originale basato su tecniche pubbliche.

## Parametri

| ID | Intervallo | Predefinito | Note |
|---|---|---|---|
| `mode` | Shift, Harmony | Shift | trasposizione / armonia |
| `quality` | Low latency, High quality | High quality | la latenza e' dichiarata: High quality = un frame STFT (2048 campioni a 44.1/48 kHz, 4096 a 88.2/96 kHz), Low latency = mezzo grano da 46 ms + 2 campioni |
| `formant` | bool | off | mantiene l'inviluppo spettrale (solo High quality) |
| `formantShift` | -12 .. +12 st | 0 | sposta l'inviluppo spettrale (solo High quality) |
| `semitones`, `cents` | -24 .. +24, -100 .. +100 | 0 | modo Shift; l'editor mostra l'intervallo musicale |
| `mix` | 0 .. 100 % | 100 | modo Shift, secco/effetto (il secco e' ritardato della latenza) |
| `direct`, `directLevel`, `directPan`, `directDelay` | bool, -60..+12 dB, -100..100 %, 0..500 ms | on, 0, 0, 0 | modo Harmony: segnale non trasposto (allineato in latenza) |
| `on1..6`, `level1..6`, `pan1..6`, `delay1..6` | bool, -60..+12 dB, -100..100 %, 0..500 ms | voci 1-2 attive, -3 dB | voci del modo armonia (alimentate con L+R) |
| `pitch1..6`, `cents1..6`, `formant1..6` | -24..+24 st, -100..100 ct, -12..+12 st | 4, 7, -5, 12, -12, 9 / 0 / 0 | `formant1..6` si somma a `formantShift` |
| `animation` | 0 .. 100 % | 0 | variazione casuale lenta di intonazione (fino a +-18 ct) e di tempo (0..12 ms) per voce |
| `link` | bool | off | tutte le voci usano il livello della voce 1 |
| `outGain` | -24 .. +12 dB | 0 | |

## Comportamento

- High quality: vocoder di fase originale (STFT con finestra di Hann, passo = frame/4) con rilevamento dei picchi
  spettrali; la regione d'influenza di ogni picco viene traslata di `round(f*rapporto)-bin` e ruotata di una fase comune che
  avanza alla vera frequenza traslata (blocco di fase, i parziali restano coerenti). A 0 st esatti e senza elaborazione
  della formante i frame passano invariati. Formante: stima "true envelope" cepstrale (lifter = fs/450, due iterazioni di
  raffinamento), divisa prima della traslazione e riapplicata a `bin / rapportoFormante` (guadagno limitato a 0.03..30).
- Low latency: shifter granulare a due letture su linea di ritardo (grano 46 ms, finestre di Hann complementari).
  Ogni volta che una lettura riparte
  da capo viene posta, entro `fs/120` campioni piu' all'interno della linea di ritardo (mai piu' vicino alla testa di
  scrittura, quindi la latenza dichiarata non cambia), all'offset con la migliore correlazione normalizzata con l'uscita
  recente dell'altra lettura (96 punti, passo 2), cosi' le due letture restano in fase durante il crossfade. I test
  verificano la frequenza dominante entro +-1 % del bersaglio vero e +-5 cent a 220 e 880 Hz. I controlli di formante non
  agiscono: l'editor li disattiva (grigi) con Low latency.
- Cambiare `quality` o `mode` azzera gli shifter. La latenza dichiarata segue `quality` (aggiornata dal thread dei
  messaggi; se l'host automatizza `quality` dal thread audio, la nuova latenza arriva al successivo aggiornamento dell'editor).
- L'uscita e' ripulita (NaN/Inf a 0) e limitata a +-8.

## Test (44.1 e 96 kHz)

Controlli comuni (fuzz, stato, mono, bypass per entrambe le qualita', traduzioni, testo dei parametri, preset, editor) piu':
+12/-12 st su 440 Hz -> 880/220 Hz (+-1 %, entrambi i modi), trasposizione frazionaria, purezza spettrale (High quality >= 95 %
dell'energia entro +-2 % del bersaglio) e assenza di click (salto massimo tra campioni <= 1.5 picco 2 pi f / fs), picco
dell'inviluppo di un treno di impulsi filtrato entro +-15 % con conservazione della formante (e oltre 15 % senza), passaggio
esatto ritardato a 0 st, voci dell'armonizzatore.
