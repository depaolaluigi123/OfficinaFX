[English](SPEC.md) | **Italiano**

# Officina Loudness Waveshaper (`Olsh`)

Potenziatore di volume e densità: un waveshaper statico polinomiale dispari che aumenta il livello percepito senza limitazione udibile.

Trasferimento `y = (1 - e) x + e s(x)` con `e` = effetto e `s` polinomio dispari monotono con `s(0) = 0`, `s(1) = 1` e pendenza tra 1,25 e 1,875 nell'origine. Il controllo `curve` modifica `s` da un forte sollevamento dei livelli bassi (-50), passando per una curva più arrotondata (0), fino a una curva dolce che arrotonda solo i picchi (+50). In [-1, 1] il trasferimento è monotono e |y| <= 1. Il waveshaper lavora con sovracampionamento 4x; solo la sua differenza dall'ingresso viene sovracampionata e filtrata, mentre la parte lineare passa per un semplice ritardo pari alla latenza dichiarata: con effetto 0 (o interruttore dell'effetto spento) l'uscita è un null esatto. Con `bandSplit` il segnale è diviso a 250 Hz e 3 kHz e ogni banda viene elaborata a parte (la parte lineare resta il segnale originale). `clip0dB` taglia l'uscita finale a 0 dBFS (dopo il guadagno d'uscita).

Gli id dei parametri sono in `src/LoudnessWaveshaperIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.
