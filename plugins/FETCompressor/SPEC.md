**English** | [Italiano](SPEC-it.md)

# Officina FET Compressor (`Ofet`)

Fast field-effect-transistor style peak compressor with an oversampled saturation stage.

## Parameters

- `input` -inf...+40 dB (drive into the fixed -10 dBFS threshold; -60 dB is the minimum and means -inf), `output` -inf...+20 dB, `attack` 1...7 (800 us ... 20 us, 7 = fastest), `release` 1...7 (1100 ms ... 50 ms).
- `ratio` (4, 8, 12, 20, All: All over-compresses, the reduction curve keeps rising 6 % faster than the input beyond the threshold, and adds 2nd/3rd harmonics), `compOff` (no gain reduction: the signal only goes through the coloured amplifier), `revision` (Clean | Dirty: Dirty adds odd-harmonic saturation and a 20 % faster release).
- `analog` 0...100 % (saturation amount and hiss up to -100 dBFS), `mix` (parallel, dry delayed by the oversampler latency), `meter` (GR | Out, GUI only).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Peak detector with instant rise, program-dependent release (shorter after brief reductions), 2 dB knee. The asymmetric saturation (biased tanh with DC removal, slope 1 at the origin) runs at twice the sample rate with a linear-phase half-band oversampler; the plugin reports its latency (the dry path of `mix` and the host bypass are compensated).
- Deviations: the input/output controls stop at -60 dB (shown as -inf) instead of reaching real minus infinity. The detector is feed-forward with feedback-style ballistics (a true feedback loop at 20:1 with a 20 microsecond attack is not stable in discrete time), so the static ratios are exactly the selected ones.

## GUI

Two segmented ladders (selected meter and input level), compressor and colour sections; brick-red accent.

## Tests

Attack 7 reaches 90 % of the reduction in under 0.5 ms (5 kHz burst, latency compensated); ratio All reduces more than 20:1 at +10 dB over the threshold; static ratios 4 and 12; compOff gives no reduction; compOff still colours; input at minimum silences the wet path; mix 0 = delayed dry; scale endpoints; latency matches the impulse; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.
