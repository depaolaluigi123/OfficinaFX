<details open>
<summary><b>EN English</b></summary>

# Officina Loudness Waveshaper (`Olsh`)

Loudness and density enhancer: a static odd polynomial waveshaper that raises the perceived level without audible limiting.

Transfer `y = (1 - e) x + e s(x)` with `e` = effect and `s` a monotonic odd polynomial with `s(0) = 0`, `s(1) = 1` and slope between 1.25 and 1.875 at 0. The `curve` control morphs `s` from a strong low-level lift (-50) through a rounder curve (0) to a gentle one that only rounds the peaks (+50). Inside [-1, 1] the transfer is monotonic and |y| <= 1. The shaper runs at 4x oversampling; only its difference from the input is oversampled and filtered, while the linear part goes through a plain delay equal to the reported latency, so effect 0 (or the effect switch off) is an exact null. With `bandSplit` the signal is split at 250 Hz and 3 kHz and each band is shaped separately (the linear part stays the original signal). `clip0dB` hard-clips the final output at 0 dBFS (after the output gain).

Parameter ids are in `src/LoudnessWaveshaperIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Loudness Waveshaper (`Olsh`)

Potenziatore di volume e densità: un waveshaper statico polinomiale dispari che aumenta il livello percepito senza limitazione udibile.

Trasferimento `y = (1 - e) x + e s(x)` con `e` = effetto e `s` polinomio dispari monotono con `s(0) = 0`, `s(1) = 1` e pendenza tra 1,25 e 1,875 nell'origine. Il controllo `curve` modifica `s` da un forte sollevamento dei livelli bassi (-50), passando per una curva più arrotondata (0), fino a una curva dolce che arrotonda solo i picchi (+50). In [-1, 1] il trasferimento è monotono e |y| <= 1. Il waveshaper lavora con sovracampionamento 4x; solo la sua differenza dall'ingresso viene sovracampionata e filtrata, mentre la parte lineare passa per un semplice ritardo pari alla latenza dichiarata: con effetto 0 (o interruttore dell'effetto spento) l'uscita è un null esatto. Con `bandSplit` il segnale è diviso a 250 Hz e 3 kHz e ogni banda viene elaborata a parte (la parte lineare resta il segnale originale). `clip0dB` taglia l'uscita finale a 0 dBFS (dopo il guadagno d'uscita).

Gli id dei parametri sono in `src/LoudnessWaveshaperIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
