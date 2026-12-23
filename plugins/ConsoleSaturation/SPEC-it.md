[English](SPEC.md) | **Italiano**

# Officina Console Saturation (`Ocon`)

Colore da canale di mixer / ampli a valvole: quattro modelli, stadio drive con saturatore a tetto a 2x, passa-alto, bass lift, tono (solo Tube amp), variazione tra canali, rumore, diafonia, spread e mix dry/wet.

## Parametri

Id in `src/ConsoleSaturationIds.h`. Default fra parentesi.

- `model`: Clean console / Warm console / Bright console / Tube amp [Clean].
- `drive` 0..100 % [30]; 0 è trasparente. `style` Subtle / Mojo [Subtle]; Mojo distorce di più.
- `inputTrim`, `outputTrim` -24..+24 dB [0].
- `highPass` 0..120 Hz [0]; sotto 20 Hz appare e agisce come Off. `bassLift` 0..100 % [0].
- `toneLow`, `toneHigh` -10..+10 dB [0]; agiscono solo in Tube amp.
- `noise` 0..100 % [0]; `crosstalk` -40..0 dB [-40]; -40 o meno è Off; `variation` 0..100 % [0] (piccole differenze tra i canali); `spread` 0..100 % [0]; `mix` 0..100 % [100].
- Inoltre `mono` e il `bypass` dell'host. Il misuratore drive mostra il picco del segnale normalizzato rispetto al tetto dello stadio (0 dB = tetto raggiunto).

## DSP

Catena: trim d'ingresso, passa-alto, bass lift, pre-enfasi bright (modello Bright), stadio drive a 2x, de-enfasi bright, EQ di colore del modello (warm o tono valvolare), trim d'uscita, variazione tra canali, rumore, diafonia, spread, mix con il dry allineato in latenza. Lo stadio è `y = C (f(x/C + bias) - f(bias))` con `f(u) = u / (1 + |u|^p)^(1/p)`; il tetto C scende da 60 dB sopra il valore finale a drive 0 (stadio trasparente) al tetto del modello a drive 100. Il modello Tube amp ha una polarizzazione che produce armoniche pari.

## Latenza

Latenza dell'oversampler, comunicata all'host; il dry del mix è ritardato della stessa quantità.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/consolesaturation_tests.cpp`). Drive 0 piatto entro 0,1 dB per ogni modello; THD cresce in modo monotono col drive per ogni modello e supera 1 % a drive 100; seconda armonica del Tube amp oltre 10 volte quella del Clean; THD Strong oltre 1,5 volte Subtle; in Tube amp i toni danno oltre 5 dB di enfasi a 60 Hz e oltre 5 dB di taglio a 12 kHz rispetto a 1 kHz, mentre Clean resta invariato entro 0,2 dB; passa-alto a 30 Hz sotto -20 dB, 2 kHz invariato entro 0,2 dB; bass lift oltre 2,5 dB a 50 Hz; mix 0 uguale al dry ritardato (differenza < 1e-6); default silenziosi (< -140 dB), rumore al 100 % fra -75 e -50 dB, diafonia -20 dB entro 1 dB; la variazione differenzia i canali di oltre 0,1 dB e lo spread allarga di oltre 6 dB. Fuzz, round trip dello stato, mono (anche con variazione e rumore), bypass, latenza, traduzioni, testo parametri, preset, rendering editor.

## Limiti noti

- I modelli sono curve di colore generiche, non misure di hardware specifico.
- Variazione e rumore sono sintetici e casuali per istanza; non sono ripetibili fra sessioni.
- I controlli di tono non fanno nulla nei tre modelli di mixer.

Testi GUI inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.
