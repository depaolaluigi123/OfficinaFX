**English** | [Italiano](SPEC-it.md)

# Officina Diode Compressor (`Odio`)

Diode-bridge style compressor with a peak limiter and a sibilance emphasis in the sidechain.

## Parameters

- `input` -20...+20 dB, `compress` 0...100 (threshold = -0.4 dB per step), `ratio` 1.5...20 (20 = infinity), `attack` 0.1...20 ms, `releaseComp` 50...2000 ms, `output` -24...+24 dB, `mix`.
- `limit` + `limitLevel` -20...0 dBFS + `releaseLimit` 20...800 ms: brickwall peak limiter after the output gain (the ceiling is never exceeded by the wet signal).
- `deEss` (Off | 4k | 6k | 8k | 10k): +12 dB peaking emphasis in the compressor sidechain only, so sibilance triggers more reduction; `analog` 0...100 % (odd-harmonic diode-style saturation).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Stereo-linked peak detector, 6 dB knee, attack/release applied to the reduction in dB. The limiter reaches ceiling/peak instantly and recovers smoothly (zero latency, no look-ahead). Zero latency overall. No noise source.

## GUI

Two 'bead' lanes (compressor and limiter reduction) with tick marks, compressor and limiter sections; violet accent.

## Tests

Limiter ceiling respected (sine and full-scale noise, brickwall); sibilance emphasis increases the reduction for 8 kHz vs 500 Hz and is neutral when off; static ratio; compress knob moves the threshold; analog adds odd harmonics only; mix 0 = dry; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.
