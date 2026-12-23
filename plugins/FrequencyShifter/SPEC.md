**English** | [Italiano](SPEC-it.md)

# Officina Frequency Shifter (`Ofsh`)

A frequency shifter (single sideband modulation) and a ring modulator in one plugin. The shifter moves every partial by the same number of Hz, so harmonic sounds become inharmonic: slow shifts give phasing and barber-pole effects, large shifts give metallic or "falling" colours. A delay with shifted feedback turns it into an endlessly rising or falling echo.

## Parameters

Ids in `src/FreqShiftIds.h`. Defaults in brackets.

- `mode`: Shift / Ring [Shift].
- `frequency` -5000..+5000 Hz [50]: shift in Shift mode (positive = up, negative = down), carrier frequency `|f|` in Ring mode. The knob is skewed: `f = sign * 5000 * |2n - 1|^3`, n = 0..1 (the middle of the knob is 0 Hz, three quarters is 625 Hz).
- `fine` -10..+10 Hz [0]: added to `frequency`.
- `spread` 0..100 % [0]: the left channel uses `f`, the right channel `f * (1 - 2 * spread)`; at 50 % the right channel is not shifted, at 100 % it is shifted the opposite way.
- `feedback` 0..95 % [0], `delayTime` 0..500 ms [0], `sync` on/off [off], `division` [1/8]: the shifted output goes back to the input through a delay. With `sync` on the delay is a note value (1/32 .. 1/1, straight, dotted or triplet) at the host tempo (120 bpm without a host), at most 2 s.
- `lfoRate` 0.01..20 Hz, logarithmic [0.5], `lfoDepth` 0..1000 Hz, skewed [0]: a sine LFO that adds up to `depth` Hz to the shift.
- `waveform`: Sine / Triangle / Square [Sine], the Ring carrier. Not used in Shift mode.
- `mix` 0..100 % [100], `outGain` -24..+24 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input L/R, output L/R.

## DSP

Per channel: sanitise (NaN/Inf to 0), mono sum when `mono` is on (`(L+R)/2`, processed once and copied), then everything between the input and the mix runs at twice the sampling rate (`ofx::dsp::AlignedOversampler`, one stage, state in double precision).

**Shifter.** A pair of all-pass chains in `z^-2` (14 sections, the second chain with one more sample of delay) whose outputs differ by 90 degrees. The coefficients are computed in `prepare` from an elliptic half-band design with a transition width of 30 Hz (`tr = 2 * 15 Hz / fs2`), turned by a quarter of the sampling rate so that the poles lie on the real axis. With the in-phase output `I` and the quadrature output `Q`, the output is `I cos(phi) - Q sin(phi)`; `phi` is a double precision accumulator wrapped to 0..2 pi, so a negative frequency selects the other sideband. At `f = 0` the output is the first chain only: a pure all-pass.

**Ring modulator.** The input times a carrier of frequency `|f|`, amplitude 1. Triangle and square are aligned with the sine (peak at 90 degrees, rising zero crossing at 0) and band-limited with a 4-point polyBLAMP / polyBLEP at the 2x rate. With a sine carrier a sine input gives two sidebands at -6 dB each.

**Frequency control.** `frequency + fine` is smoothed linearly over 20 ms; the LFO times its (smoothed) depth is added afterwards; then the spread is applied. Mode changes and waveform changes cross-fade over 20 ms and 10 ms; both algorithms run all the time so their states are always valid.

**Feedback.** Shifter output -> delay (at the 2x rate, Hermite interpolation, at least one sample of the 2x domain in the loop) -> DC blocker (10 Hz) -> soft saturation (identity up to -6 dBFS, smooth knee, ceiling 0.8) -> gain (`feedback`, at most 0.95) -> added to the input of the shifter. Delay changes glide over 100 ms (the echoes bend in pitch while it moves). Each pass through the loop shifts by `f` once more, so the repeats climb or fall in steps of `f`. In Ring mode each pass applies the carrier again.

**Mix and output.** `out = (dry * (1 - mix) + wet * mix) * gain`, both smoothed over 20 ms. The dry signal is read from a ring buffer delayed by the latency, so at `mix = 0` the plugin is an exact (bit for bit) copy of the delayed input. The output is clamped to +-32.

## Latency

Constant in both modes: the latency of the half-band oversampler (49 samples at 44.1 kHz and 96 kHz, queried at prepare time), reported with `setLatencySamples`. The dry path is delayed by exactly the same number of samples. The phase delay of the all-pass pair (large near 15 Hz, a few samples above 1 kHz) is part of the effect and is not compensated.

## GUI

Base size 680 x 380, accent lilac (#B58BD6). Left panel SHIFT: Shift/Ring selector, the big Frequency knob, Fine and Spread. Top centre: a schematic line spectrum (not an FFT) with three input partials and where the shifter or ring modulator puts them, including the feedback repeats; with `spread` above 0 the right channel is drawn mirrored below the left one. Panels MOTION (LFO rate and depth, carrier waveform), FEEDBACK (amount, delay time, sync, division) and OUTPUT (input and output meters, mix, output gain). English and Italian texts. Double click on Frequency or Fine sets 0 Hz (the parameter default of Frequency is 50 Hz, used by the host).

## Tests

Run at 44.1 and 96 kHz (`tests/freqshift_tests.cpp`), measured values are printed. Generic: fuzz, state, mono (also in Ring mode), bypass, latency, translations, parameter text, presets, editor. Specific: the Hilbert pair (unwanted sideband below -60 dB from 30 Hz to 18 kHz at 2x of the test rate and at 88.2 and 192 kHz, phase error, magnitude); +100 Hz on 50 Hz, 200 Hz, 1, 5 and 12 kHz (frequency within 0.1 Hz, opposite sideband below -50 dB, gain 0 +-0.2 dB); negative shift with fine; the frequency range; spread 100 % (opposite directions) and 50 %; Ring sine (two sidebands at -6 dB, carrier below -80 dB); square carrier at 4 kHz (everything that a perfect square would not produce below -55 dB re the strongest sideband); carrier peaks; mix 0 bit exact against the delayed input (Ring, feedback, LFO and spread on); `f = 0` flat within 0.2 dB from 30 Hz to 18 kHz; feedback 95 % with 10 s of full-scale noise below +12 dBFS and decaying afterwards (delay 0 and 37 ms); echo time of the free delay and of the synced one; LFO sweep; no click on jumps of frequency, mode, waveform, delay, mix and spread; independence from the block size (null below -120 dB).

## Known limits

- The shifter is not linear phase: below about 100 Hz the all-pass pair delays the signal by tens of milliseconds, which is audible on transients of bass material when the mix is below 100 %. Image rejection is -60 dB at 30 Hz and better than -68 dB from 70 Hz upwards (at 44.1 kHz; -60 dB at 30 Hz at 96 kHz); below 15 Hz there is no 90 degree relation.
- Shifted components that go below 0 Hz come back mirrored, and those above the Nyquist frequency of the host rate are removed by the half-band filter of the oversampler.
- The synced delay is limited to 2 s; the free one to 500 ms.
- Ring modulation with a sine carrier at 0 Hz gives silence or a constant, as any ring modulator does.
- With feedback close to 95 % the level can build up to about +10 dBFS on loud broadband material; the saturation keeps it bounded.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
