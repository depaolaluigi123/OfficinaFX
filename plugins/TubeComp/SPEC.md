**English** | [Italiano](SPEC-it.md)

# Officina Tube Comp (`Otcp`)

Tube style compressor (remote-cutoff gain stage) with six time-constant presets and a mid/side mode.

## Parameters

- Per channel: `inputL/R` -20...+20 dB, `thresholdL/R` 0...10 (threshold = -3 dB per step), `timeConstantL/R` 1...6, `outputL/R` -20...+20 dB.
- Time constants (attack / release): 1 = 0.2 ms / 300 ms, 2 = 0.2 / 800, 3 = 0.4 / 2000, 4 = 0.4 / 500 then 5000 (two stage), 5 = 0.8 / 2000 then 10000, 6 = 0.8 / 300, 4000 and 25000 (three stage).
- `link` (Left/Right | Linked: both channels use the left controls and a shared detector | Mid/Side: mid uses the left controls, side the right ones), `character` (Clean: 10 dB knee | Glue: 16 dB knee and extra low-order harmonics growing with the reduction), `drive` 0...100 % (tube colour), `mix`.

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Gain computer: GR = e * (1 - 1/r(e)) with r(e) = 1 + e/3, where e is the level above the threshold (soft knee). The ratio therefore grows with level (about 4:1 at +3 dB, over 30:1 at +15 dB with the clean knee). Multi-stage releases split the reduction into components with their own release times. Zero latency; no hiss.
- Deviation: Linked mode uses the left channel controls for both channels (the right controls are ignored).

## GUI

Two channel strips, glass 'tube' gain-reduction capsules with a warm glow, input/output meters, link and colour section; brass accent.

## Tests

Effective ratio grows with level; curve flat below the knee and monotonic; mid/side compresses the side independently; Left/Right independent vs Linked; time constants give increasing recovery times; Glue behaviour; drive bounded and mix 0 = dry; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.
