<details open>
<summary><b>EN English</b></summary>

# Officina Passive EQ (`Opsq`, Fx|EQ)

Passive-style program EQ plus a mid-range section, with interacting boost and cut and an optional tube make-up
stage. Olive-coloured rack GUI (880 x 480) with engraved 0-10 scales.

## Controls
| Id | Meaning |
|---|---|
| `section` | Program, Mid or Both (inactive section glides to zero gain) |
| `lowFreq` | 20, 30, 60, 100 Hz |
| `lowBoost` `lowAtten` | 0-10 each; first-order shelves, 1.8 dB and 1.2 dB per unit. The cut shelf corner is 2.5 x the boost corner, so equal settings give a lift with a dip above it |
| `highFreq` | 3, 4, 5, 8, 10, 12, 16 kHz |
| `highBoost` `bandwidth` | 0-10 bell boost (1.6 dB/unit); bandwidth from sharp (Q 3) to broad (Q 0.5) |
| `highAttenFreq` `highAtten` | 5, 10, 20 kHz first-order high shelf cut, 1.2 dB/unit |
| `lmFreq` `lmPeak` | 200, 300, 500, 700, 1000 Hz; boost 1.2 dB/unit |
| `midFreq` `midDip` | 200, 300, 500, 700, 1k, 1.5k, 2k, 3k, 4k, 5k, 7k Hz; dip 1.2 dB/unit |
| `hmFreq` `hmPeak` | 1.5, 2, 3, 4, 5 kHz; boost 1.2 dB/unit |
| `tubeDrive` `gain` `inOn` | Asymmetric anti-aliased saturation (0-100 %), make-up gain +-18 dB, EQ in/out |

Plus `mono` and host `bypass`. Frequency selectors are step-1 float parameters shown as frequencies.

## DSP notes
Fitted-biquad design shared with the other EQs of the suite (within 0.5 dB of the analog prototype up to 0.9 x Nyquist).
The dial-to-dB laws are our own. Saturation: first-order anti-derivative anti-aliasing, zero latency.

## Tests
Shared checks plus: step lists, boost + cut at 60 Hz (lift below, dip of at least 1 dB between 100 and 300 Hz),
bandwidth, high attenuation, section selection, mid peaks, plugin matches design (0.05 dB) and prototype (0.6 dB),
tube drive, gain, EQ in, flat null (< -120 dB).

## Presets
Default and six factory presets.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Passive EQ (`Opsq`, Fx|EQ)

EQ di programma in stile passivo più una sezione dei medi, con enfasi e taglio che interagiscono e uno stadio
opzionale a valvola di recupero. Interfaccia da rack color oliva (880 x 480) con scale 0-10 incise.

## Controlli
| Id | Significato |
|---|---|
| `section` | Programma, Medi o Entrambi (la sezione inattiva scorre a guadagno zero) |
| `lowFreq` | 20, 30, 60, 100 Hz |
| `lowBoost` `lowAtten` | 0-10 ciascuno; shelf del primo ordine, 1,8 dB e 1,2 dB per unità. L'angolo dello shelf di taglio è 2,5 volte quello dell'enfasi: impostazioni uguali danno un rialzo con una buca sopra |
| `highFreq` | 3, 4, 5, 8, 10, 12, 16 kHz |
| `highBoost` `bandwidth` | enfasi a campana 0-10 (1,6 dB/unità); larghezza da stretta (Q 3) a larga (Q 0,5) |
| `highAttenFreq` `highAtten` | 5, 10, 20 kHz, taglio con shelf alto del primo ordine, 1,2 dB/unità |
| `lmFreq` `lmPeak` | 200, 300, 500, 700, 1000 Hz; picco 1,2 dB/unità |
| `midFreq` `midDip` | 200, 300, 500, 700, 1k, 1,5k, 2k, 3k, 4k, 5k, 7k Hz; buca 1,2 dB/unità |
| `hmFreq` `hmPeak` | 1,5, 2, 3, 4, 5 kHz; picco 1,2 dB/unità |
| `tubeDrive` `gain` `inOn` | Saturazione asimmetrica anti-alias (0-100 %), guadagno di recupero +-18 dB, EQ inserito/escluso |

Più `mono` e `bypass` dell'host. I selettori di frequenza sono parametri float a passo 1 mostrati come frequenze.

## Note DSP
Progetto biquad adattato condiviso con gli altri EQ della suite (entro 0,5 dB dal prototipo analogico fino a 0,9 x
Nyquist). Le leggi manopola-dB sono nostre. Saturazione: anti-derivata di primo ordine, latenza zero.

## Test
Controlli comuni più: liste dei passi, enfasi + taglio a 60 Hz (rialzo sotto, buca di almeno 1 dB tra 100 e 300 Hz),
larghezza, attenuazione alta, selezione della sezione, picchi dei medi, il plugin coincide con il progetto (0,05 dB)
e con il prototipo (0,6 dB), saturazione, guadagno, EQ inserito, annullamento a piatto (< -120 dB).

## Preset
Default e sei preset di fabbrica.

</details>
