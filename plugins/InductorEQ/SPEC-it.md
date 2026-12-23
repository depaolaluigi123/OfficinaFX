[English](SPEC.md) | **Italiano**

# Officina Inductor EQ (`Oinq`, Fx|EQ)

Quattro modelli di EQ dietro un unico selettore, con uno stadio di preamplificatore opzionale. Interfaccia color ruggine (820 x 500).

## Modelli (`model`)
| Modello | Controlli |
|---|---|
| A tre bande | `hpf3`, `lf3Freq`/`lf3Gain` (shelf, Q 0,6), `mf3Freq`/`mf3Gain` (campana, Q 1,4), `hf3Gain` (shelf a 12 kHz) |
| A quattro bande | `hpf4`, `lf4*` (shelf), `lmf4*`, `hmf4*` (campane, Q 0,8 o 2,5 con `lmf4HiQ`/`hmf4HiQ`), `hf4Gain` (shelf), `lpf4` |
| Mastering | tre bande: bassi `mb*`, alti `mt*`, estremo `mx*`, ognuna con `Freq`, guadagno A `Gain` e guadagno B `GainB`, `Width` (stretta, media, larga) e `Bell` (shelf o campana); `stereoMode` Collegato / S,D / M,S stabilisce a cosa si riferiscono A e B |
| Shelf a valvola | `tlFreq` con `tlBoost` e `tlCut` (lo shelf di taglio sta a 2,5 volte l'angolo dell'enfasi: enfasi e taglio alla stessa frequenza danno un rialzo con una buca sopra), campana `tmFreq`/`tmGain`, shelf alto `thFreq`/`thGain` |

Comuni: `preampDrive` e `preampOn` (saturazione anti-alias con enfasi dei bassi, latenza zero), `inGain`, `outGain`,
`phase`, `noise` (fruscio molto basso), `stereoMode` per il mastering, `mono`, `bypass` dell'host. I selettori di
frequenza sono indici di lista (parametri float a passo 1) mostrati come frequenze.

## Note DSP
Stesso progetto biquad adattato degli altri EQ della suite (entro 0,5 dB dal prototipo analogico fino a 0,9 x Nyquist).
La saturazione usa l'anti-derivata di primo ordine al posto dell'oversampling.

## Test
Controlli comuni più: forme di ogni modello, interazione enfasi/taglio a valvola (buca sopra l'enfasi), modi stereo del
mastering (Collegato, S, D, M, S), mappatura della larghezza, la saturazione distorce più i bassi degli alti,
precisione alle alte frequenze, annullamento a piatto.

## Preset
Default e sette preset di fabbrica (tutti e quattro i modelli rappresentati).
