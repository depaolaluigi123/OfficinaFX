**English** | [Italiano](SPEC-it.md)

# Officina RIAA Phono EQ (`Oria`)

Phono equalisation: playback (de-emphasis) and record (pre-emphasis) with the public RIAA time constants, optional IEC 20 Hz roll-off, and a gain trim.

## Parameters

Ids in `src/RIAAPhonoEQIds.h`. Defaults in brackets.

- `mode`: Playback / Record / Off [Playback]. Off is a bit-transparent dry path; mode changes crossfade over 5 ms.
- `curve`: RIAA / RIAA + IEC [RIAA]. IEC adds a first-order 20 Hz high-pass (7950 us) to the playback curve.
- `gain`: -24..+24 dB, step 0.1 [0], smoothed; applied in every mode.
- Plus `mono` and the host `bypass`.

## DSP

Playback is `H(s) = (1 + s*318us) / ((1 + s*3180us)(1 + s*75us))`, normalised to 0 dB at 1 kHz, built from matched first-order sections (error against the analogue curve <= 0.5 dB up to 20 kHz). Record is the exact digital inverse of the playback sections. The IEC high-pass uses a bilinear transform pre-warped at its corner. An output safety ceiling at +27.6 dBFS bounds the result. Stereo channels are processed independently.

## Latency

0 samples (minimum-phase IIR, no look-ahead); the same in every mode.

## Tests

Run at 44.1 and 96 kHz (`tests/riaaphonoeq_tests.cpp`). Playback: 0 dB at 1 kHz within 0.05 dB, +19.3 dB at 20 Hz and -19.6 dB at 20 kHz within 0.5 dB, and every measured point within 0.5 dB of the analogue curve. Record followed by playback is flat within 0.2 dB; record shape is -19.3 / +19.6 dB at 20 Hz / 20 kHz within 0.5 dB. IEC is -3.0 dB (within 0.4) lower at the corner and unchanged at 1 kHz within 0.05 dB. Off nulls below -120 dB and gain applies within 0.1 dB. Fuzz, state round trip, mono switch, bypass, latency, translations, parameter text, presets, editor render.

## Known limits

- Only RIAA and RIAA + IEC; no other historical disc curves.
- No cartridge, load or noise model; it is an equaliser only.
- Gain is not auto-compensated; a playback boost of about 19 dB at 20 Hz can need a lower gain.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
