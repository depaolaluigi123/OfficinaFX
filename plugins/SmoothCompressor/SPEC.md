**English** | [Italiano](SPEC-it.md)

# Officina Smooth Compressor (`Osmc`)

Modern, clean, musical compressor: the everyday workhorse.

## Parameters

- `threshold` -60...0 dB, `ratio` 1...50 (50 = infinity), `attack` 0.01...500 ms, `release` 1...5000 ms, `autoRelease` (program-dependent), `releaseSync` (Off | 1/64 | 1/32 | 1/16 | 1/8 | 1/4 | 1/2 | 1 bar: release equals the note length at the host tempo, 4/4 bar).
- `punch` 0...100 %: the reduction starts only after 0...30 ms from the onset of each transient. `character` (Electro: tight 2 dB knee, release faster at low reduction | Opto: knee growing with the ratio, release slower at high reduction), `tone` (Warm: low-order harmonics proportional to the reduction | Smooth).
- `limiter` (safety limiter at -0.1 dBFS), `makeup` -12...+30 dB + `autoMakeup`, `mix`, `analog` 0...100 % (harmonics and hiss up to -100 dBFS), `outGain`, `simple` (GUI view with only Threshold, Gain and Attack).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Stereo-linked peak detector (10 ms release), reduction smoothed in dB. A synced release is the exact musical length (the character does not modify it). The `simple` parameter only affects the editor. Zero latency.

## GUI

Scrolling gain-reduction history, transfer curve with a live operating point, controls with a Simple view; mint accent.

## Tests

Static ratios within 0.5 dB; Opto knee softer; punch delays the onset (5 ms after a step); release sync follows the host tempo (mock playhead, 500 ms at 120 bpm, 1 s at 60 bpm) and Off ignores it; auto release faster after short bursts; limiter ceiling; warm harmonics; auto makeup and mix 0 = dry; no noise unless analog is raised; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.
