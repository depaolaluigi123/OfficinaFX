**English** | [Italiano](SPEC-it.md)

# Officina Impulse Response Loader - specification

Zero-latency convolution reverb (stereo, host bypass, `mono` switch). Two impulse-response slots (A / B) mixed with a crossfade. No third-party impulse responses are shipped: the built-in sources are generated in code.

## Engine
- Non-uniform partitioned convolution (own FFT code): direct form for taps 0..127, then three uniform-partition tiers (64, 512, 4096 samples) with the work spread over each block. Latency: 0 samples.
- Engines are built on a background thread and swapped atomically; the audio thread never allocates, locks or reads files. Swaps crossfade over 30 ms (the first set is applied immediately). Impulse responses are limited to 524288 samples (longer ones are cut with a fade-out).
- Sources per slot: None, File (wav, aiff, flac, ogg; 1, 2 or 4 channels), Small room, Large hall, Plate (stereo), Cabinet 1x12 / 4x12 / 2x10 (mono; filtered noise, resonances and reflections). Missing or unreadable files are reported in the editor and processed as silence.
- File paths are stored in the session state (properties `slotAPath`, `slotBPath`).

## Parameters
`sourceA`, `sourceB`, `crossfadeAB` (0..100 %), `irFormat` (Auto, Mono, Stereo, True stereo), `inGain`, `preDelay` (0..500 ms), `irStart` (0..1000 ms), `irLength` (1..100 %, 15 % fade-out), `stretch` (50..200 %, resampling), `reverse`, `normalize`, `phaseInvL/R`, 3-band EQ (`lowFreq/Gain/Q` shelf, `midFreq/Gain/Q` bell, `highFreq/Gain/Q` shelf), `delayL/R` (0..20 ms), `lowCut`, `highCut`, `dryGain`, `wetGain`, `mix`, `outGain`.
Differences from the design notes: slots are chosen with `sourceA` / `sourceB` (choice, includes "File") instead of `slotA` / `slotB`; `irLength` starts at 1 %, not 0 %.
The output passes a transparent safety limiter (linear up to +24 dBFS, asymptote +30 dBFS) so extreme gain settings stay bounded.

## Tests (44.1 and 96 kHz)
Identity IR null (< -120 dB); exact 2-tap echo (delays 50..90000, error < 1e-5); equals direct convolution (< -110 dB, several block patterns); loading never blocks (worst block < 25 ms while a 1.5 s build runs); A/B 50 % equals the average (< -100 dB); generated IRs; stretch/length; file round trip and missing file; delay/phase; plus the shared checks (fuzz, state, mono, bypass, latency, translations, parameter text, presets, editor).
