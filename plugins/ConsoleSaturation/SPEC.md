<details open>
<summary><b>EN English</b></summary>

# Officina Console Saturation (`Ocon`)

Console channel / tube-amp colour: four models, a drive stage with a 2x oversampled ceiling-based saturator, high-pass, bass lift, tone (Tube amp only), channel variation, noise, crosstalk, spread and dry/wet mix.

## Parameters

Ids in `src/ConsoleSaturationIds.h`. Defaults in brackets.

- `model`: Clean console / Warm console / Bright console / Tube amp [Clean].
- `drive` 0..100 % [30]; 0 is transparent. `style` Subtle / Mojo [Subtle]; Mojo distorts more.
- `inputTrim`, `outputTrim` -24..+24 dB [0].
- `highPass` 0..120 Hz [0]; below 20 Hz shows and acts as Off. `bassLift` 0..100 % [0].
- `toneLow`, `toneHigh` -10..+10 dB [0]; act in Tube amp only.
- `noise` 0..100 % [0]; `crosstalk` -40..0 dB [-40]; -40 or lower is Off; `variation` 0..100 % [0] (small per-channel differences); `spread` 0..100 % [0]; `mix` 0..100 % [100].
- Plus `mono` and the host `bypass`. The drive meter shows the peak of the normalised drive signal against the stage ceiling (0 dB = ceiling reached).

## DSP

Chain: input trim, high-pass, bass lift, bright pre-emphasis (Bright model), 2x oversampled drive stage, bright de-emphasis, model colour EQ (warm or tube tone), output trim, channel variation, noise, crosstalk, spread, mix with the latency-aligned dry signal. The drive stage is `y = C (f(x/C + bias) - f(bias))` with `f(u) = u / (1 + |u|^p)^(1/p)`; the ceiling C falls from 60 dB above its final value at drive 0 (so the stage is transparent) to the model ceiling at drive 100. The Tube amp model has a bias that produces even harmonics.

## Latency

Oversampler latency, reported to the host; the dry path of the mix is delayed by the same amount.

## Tests

Run at 44.1 and 96 kHz (`tests/consolesaturation_tests.cpp`). Drive 0 is flat within 0.1 dB for every model; THD rises monotonically with drive for every model and exceeds 1 % at drive 100; Tube amp second harmonic more than 10x the Clean console one; Strong THD more than 1.5x Subtle; in Tube amp the tone controls give more than 5 dB boost at 60 Hz and more than 5 dB cut at 12 kHz relative to 1 kHz, while Clean is unchanged within 0.2 dB; high-pass at 30 Hz below -20 dB, 2 kHz unchanged within 0.2 dB; bass lift above 2.5 dB at 50 Hz; mix 0 equals the delayed dry (difference < 1e-6); defaults silent (< -140 dB), noise at 100 % between -75 and -50 dB, crosstalk -20 dB bleeds -20 dB within 1 dB; variation differentiates channels by more than 0.1 dB and spread widens by more than 6 dB. Fuzz, state round trip, mono switch (also with variation and noise), bypass, latency, translations, parameter text, presets, editor render.

## Known limits

- Models are generic colour curves, not measurements of specific hardware.
- Variation and noise are synthetic and per instance random; they are not repeatable between sessions.
- Tone controls do nothing in the three console models.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
