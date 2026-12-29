**English** | [Italiano](SPEC-it.md)

# Officina Reverb - specification

Algorithmic reverb (stereo, host bypass, `mono` switch). Twelve algorithms: Room, Hall, Chamber, Plate (four voicings: bright short, neutral, warm, dark long), Ambience, Church, Spring-like, Reverse, Gated, Non-linear, Bloom (the onset swells through a rising sparse filter ahead of the tail), Vintage Digital (band limit, low sample rate and coarse converters around the tail, stronger modulation).

## Engine
- Tail: 16-line feedback delay network with Hadamard mixing, Hermite-interpolated modulated delays, in-loop allpass diffusion, three-band decay (low / mid / high ratios and crossover frequencies) derived from the RT60, input diffusers, tail density and diffusion controls.
- Early reflections: designed tap patterns per model (Off, Small room, Large room, Hall, Studio, Stage) with distance, room size, variation, absorption and low cut.
- Spring-like is a model of three dispersive loops per channel feeding the network. Reverse, Gated and Non-linear shape the tail with onset-triggered envelopes (they are envelope emulations, not true reversal).
- Pre-delay (ms or tempo sync), build-up, width, decorrelation, input filters, four-band output EQ, ducking / expanding dynamics, freeze, drive, analog noise, wet/dry, dry / wet levels, wet only.
- Real-time safe: no allocation or locking in the audio path, denormal protection, bounded output; control-rate smoothing (32 samples).

## Tests (44.1 and 96 kHz)
RT60 at 1 kHz within +-15 % of `decay` (measured +-2.5 %, octave band, T30 extrapolated); band ratios change the decay; L/R tail correlation |c| < 0.5 (measured < 0.05); width 0 is mono; freeze drops less than 1 dB/s (measured about 0.3); bounded at extremes; algorithm switching while playing; dry-only path bit-exact; wet loudness -7..+1 dB relative to input (measured -4.3..-5.6); tail smoothness (spectral roughness < 10 dB, autocorrelation peak < 0.2, normalised echo density > 0.85); pre-delay; early reflection pattern; reverse / gated / non-linear envelopes; build-up; ducking; expander; output EQ; input filters; plate voicings and damper; every preset; plus the shared checks.
The tolerances marked "mine" in the test source (roughness, autocorrelation, echo density, wet loudness window) were defined by the author, not given by the design notes.
