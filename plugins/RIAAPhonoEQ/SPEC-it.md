[English](SPEC.md) | **Italiano**

# Officina RIAA Phono EQ (`Oria`)

Equalizzazione fono: riproduzione (de-enfasi) e registrazione (pre-enfasi) con le costanti di tempo RIAA pubbliche, roll-off IEC a 20 Hz opzionale e trim di guadagno.

## Parametri

Id in `src/RIAAPhonoEQIds.h`. Default fra parentesi.

- `mode`: Riproduzione / Registrazione / Off [Riproduzione]. Off è un percorso dry trasparente; i cambi di modo hanno un crossfade di 5 ms.
- `curve`: RIAA / RIAA + IEC [RIAA]. IEC aggiunge un passa-alto del primo ordine a 20 Hz (7950 us) alla curva di riproduzione.
- `gain`: -24..+24 dB, passo 0,1 [0], smussato; attivo in ogni modo.
- Inoltre `mono` e il `bypass` dell'host.

## DSP

La riproduzione è `H(s) = (1 + s*318us) / ((1 + s*3180us)(1 + s*75us))`, normalizzata a 0 dB a 1 kHz, con sezioni del primo ordine accoppiate (errore rispetto alla curva analogica <= 0,5 dB fino a 20 kHz). La registrazione è l'inversa digitale esatta delle sezioni di riproduzione. Il passa-alto IEC usa la trasformata bilineare con pre-warping sull'angolo. Un tetto di sicurezza in uscita a +27,6 dBFS limita il risultato. I canali sono elaborati in modo indipendente.

## Latenza

0 campioni (IIR a fase minima, nessun look-ahead); uguale in ogni modo.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/riaaphonoeq_tests.cpp`). Riproduzione: 0 dB a 1 kHz entro 0,05 dB, +19,3 dB a 20 Hz e -19,6 dB a 20 kHz entro 0,5 dB, ogni punto misurato entro 0,5 dB dalla curva analogica. Registrazione seguita da riproduzione piatta entro 0,2 dB; forma di registrazione -19,3 / +19,6 dB a 20 Hz / 20 kHz entro 0,5 dB. IEC è -3,0 dB (entro 0,4) all'angolo e invariato a 1 kHz entro 0,05 dB. Off con null sotto -120 dB e guadagno entro 0,1 dB. Fuzz, round trip dello stato, mono, bypass, latenza, traduzioni, testo parametri, preset, rendering editor.

## Limiti noti

- Solo RIAA e RIAA + IEC; nessuna altra curva storica per dischi.
- Nessun modello di testina, carico o rumore: è solo un equalizzatore.
- Il guadagno non è compensato automaticamente; l'enfasi di circa 19 dB a 20 Hz in riproduzione può richiedere un guadagno minore.

Testi GUI inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.
