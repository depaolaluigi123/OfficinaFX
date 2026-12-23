**English** | [Italiano](SPEC-it.md)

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
