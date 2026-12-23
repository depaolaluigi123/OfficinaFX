**English** | [Italiano](SPEC-it.md)

# Officina Opto Compressor (`Oopt`)

Optical-cell style leveling amplifier: two main knobs and a mode switch.

## Parameters

- `peakReduction` 0...100 (sidechain gain 0...+40 dB against a fixed -20 dBFS threshold), `gain` 0...40 dB output makeup, `mode` (Compress: ~3:1 with a 10 dB knee | Limit: very high ratio, 3 dB knee).
- `cell` (A: two-stage release, about 60 ms to half of the reduction, then 1...5 s depending on how long and how hard the signal was compressed | B: single, faster and more linear release of 0.3...1.5 s).
- `hfEmphasis` 0...100 % (sidechain high shelf up to +10 dB at 2 kHz and low shelf down to -6 dB at 200 Hz), `analog` 0...100 % (soft tube-like saturation and a little hiss, none at 0), `mix`, `outGain`, `vuMode` (GR | In | Out: what the lamp ring shows; GUI only).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Detector: 5 ms RMS-like on the stereo-linked sidechain. The cell model keeps a slow memory of the applied reduction; attack is level dependent (about 10 ms, faster when far above). Zero latency.
- Cell A splits the reduction into a fast part (60 ms release) and a slow part (half of the target, charged with a 350 ms time constant) whose release lasts 1...5 s according to the memory.

## GUI

Original round 'cell lamp' with a 28-segment LED ring whose glow follows the optical cell; amber accent.

## Tests

Two-stage release (recovery to 3 dB takes longer after 2 s than after 0.2 s); cell B releases faster than A after long compression; Limit reduces more than Compress; peak reduction scales the amount; HF emphasis makes highs trigger more; mix 0 = dry and no noise by default; analog is bounded; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.
