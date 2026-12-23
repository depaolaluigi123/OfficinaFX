**English** | [Italiano](SPEC-it.md)

# Officina Chorus (`Ochr`)

Chorus and ensemble built on modulated delay lines. Chorus mode has one to four voices spread in the stereo field; ensemble mode has three taps, each moved by a slow and a faint fast sine, for the thick string-machine movement. The wet signal has a low cut and a tone low-pass. No latency.

## Parameters

Ids in `src/ChorusIds.h`. Defaults in brackets.

- `mode`: Chorus / Ensemble [Chorus].
- `voices` 1..4, integer [2]. Ignored in ensemble mode (the knob is disabled there).
- `rate` 0.05..8 Hz, logarithmic [0.6].
- `depth` 0..100 % [40].
- `delay` 2..30 ms, centre delay of the voices [10].
- `width` 0..100 % [100]: voice spread in the stereo field and phase offset between the channels.
- `lowCut` 20..500 Hz, logarithmic [100]: 12 dB/octave high-pass on the wet signal only.
- `tone` 1..20 kHz, logarithmic [12 kHz]: 6 dB/octave low-pass on the wet signal only.
- `mix` 0..100 % [50]; `outGain` -24..+12 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input L/R, output L/R.

Presets: Default, Slow And Wide, Subtle Vocal, Twelve Strings, Ensemble, Dense Ensemble, Mono Safe.

## DSP

Per channel a Hermite fractional delay line (state in double). Delay of a tap: `delay(t) = delay + A sin (phase)`, with the modulation amplitude

`A (ms) = depth/100 * min (5, 0.9 (delay - 0.5)) / max (1, rate)`

so that the swing never reaches the line start and fast rates do not go out of tune. Peak pitch deviation of one sine-modulated tap: `2 pi * rate * A(s)` (as a fraction of the frequency; 3.1 % at rate 1 Hz, depth 100 %, delay 10 ms). Above 1 Hz the deviation stays constant because A falls as 1/rate.

**Chorus.** Voice k of N has phase `k/N`; the right channel is offset by `0.25 * width` cycles. Voices are spread in pan from -width to +width (a single voice stays in the centre) with a balance law that has unity gain at the centre. The wet sum is divided by `sqrt (N)`. At width 0 left and right are identical for a mono input.

**Ensemble.** Three taps at phases 0, 1/3, 2/3. Each tap moves with `(sin (slow) + 0.12 sin (fast)) / 1.12`: the slow sine runs at `rate`, the fast one at `8.7 * rate` limited to 7 Hz. The right channel uses the phases rotated by `width / 6` cycles. The taps are spread in pan like three chorus voices. The fast component adds up to `2 pi * 7 * 0.12 * A` to the deviation.

**Wet path.** Taps -> high-pass (`lowCut`) -> one-pole low-pass (`tone`) -> mix. Mix law: `dry = cos (mix pi/2)`, `wet = sin (mix pi/2)`, so mix 0 is an exact copy of the input (bit exact at 0 dB output gain) and mix 100 is wet only; the equal-power middle is -3 dB each.

**Smoothing.** Delay, depth, rate, width and the voice phase offsets glide in 100 ms (the pitch moves a little while they glide, no clicks); mix, output gain, filters and voice gains in 20 ms. Changing `mode` fades the wet signal out (15 ms), switches, and fades it in (15 ms). Changing `voices` fades voices in or out while the phases of the others glide to their new positions. Results do not depend on the block size (filter coefficients refresh every 16 samples counted from the start).

`mono`: the input is summed (L+R)/2, processed once with all voices at the same gain, and copied to both outputs. Non-finite input is replaced by 0; if the wet path ever became non-finite the state is reset and the block is silent. Output is limited to +-32.

## Latency

0 samples at every rate. The dry signal is never delayed, so no alignment is needed.

## Known limits

- The editor view draws the delay curves from the parameters; the dots follow the real LFO phase, and in ensemble mode the fast sine of the drawing is only approximately locked to the real one.
- At mix 50 % with width 100 % the mono sum has comb notches (dry against a delayed copy); the mono-sum test accepts at most 6 dB deviation of any third-octave band from the median trend for every factory preset. Use `width` and `mix` lower, or the Mono Safe preset, for material that is often summed to mono.
- Parameter changes of delay or rate bend the pitch of the wet signal while they glide.
