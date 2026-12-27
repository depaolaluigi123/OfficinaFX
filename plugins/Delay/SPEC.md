**English** | [Italiano](SPEC-it.md)

# Officina Delay (`Odly`, Fx|Delay)

One delay with four engines, selected by `engine`: **Single**, **Ping-pong**, **Multi-tap** (6 taps plus a
feedback tap) and **Multiband** (3 bands, each with its own delay). Original DSP, written from public
techniques only. Stereo, with the suite-wide `mono` and `bypass` parameters. Tempo sync follows the host
(fallback 120 BPM).

## Parameters

Common (all engines):

| ID | Range | Default | Notes |
|---|---|---|---|
| `engine` | Single, Ping-pong, Multi-tap, Multiband | Single | |
| `time` | 1 ms .. 4 s (log) | 350 ms | used when `sync` is Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | |
| `feedback` | 0 .. 110 % | 35 % | above 100 % only the limiter keeps it bounded |
| `mix` | 0 .. 100 % | 30 % | 0 = bit-exact dry, no latency |
| `outGain` | -24 .. +12 dB | 0 dB | |
| `hiPass`, `loPass` | 20 .. 2000 Hz, 200 Hz .. 20 kHz | 20 Hz, 20 kHz | in the feedback loop |
| `character` | Digital, Analog, Tape, LoFi | Digital | |
| `modRate`, `modDepth` | 0.05 .. 10 Hz, 0 .. 10 ms | 0.5 Hz, 0 | |
| `width` | 0 .. 200 % | 100 % | mid/side spread of the wet signal |
| `phaseL`, `phaseR` | bool | off | polarity of the wet channels |
| `freeze` | bool | off | loops the current buffer, input muted |
| `duck`, `duckRelease` | 0 .. 100 %, 20 ms .. 2 s | 0, 300 ms | |
| `offset` (ping-pong) | 0.25 .. 4 x | 1 | R time / L time |
| `snap` | bool | off | snaps tap times to the 1/16 note grid |
| `reverse` (single, ping-pong) | bool | off | repeats played backwards; dimmed in the other engines |

Multi-tap, tap k = 1..6: `tapOnK`, `tapTimeK`, `tapSyncK`, `tapGainK`, `tapPanK`, `tapFilterK` (Off, LP, HP,
BP), `tapFreqK`. Feedback tap: `fbTapTime`, `fbTapSync`, `fbTapGain`, `fbTapPan`, `fbTapFilter`, `fbTapFreq`,
and `fbSource` (which tap feeds back).
Multiband: `split1`, `split2` (LR4 crossovers, phase compensated); per band k = 1..3: `bandMuteK`, `bandTimeK`,
`bandSyncK`, `bandFeedbackK`, `bandGainK`, `bandCrossK` (L/R cross feed), `bandModRateK`, `bandModDepthK`.

## Behaviour

- Delay times are smoothed (40 ms) and read with Hermite interpolation. Repeats go through a high-pass / low-pass
  and a per-repeat character stage; the loop is limited (soft limiter plus DC blocker) so no setting can blow up.
- Ping-pong alternates the repeats between the channels; `offset` scales the right time.
- Multi-tap draws six taps (and the feedback tap) on a draggable timeline in the GUI; the tap tempo button
  sets `time`.
- Freeze latches the current loop content and mutes the input; duck lowers the wet signal while the input is loud.

## Interpretations and deviations from the design note

- `time` / `feedback` are not used by Multiband (each band has its own time / feedback).
- Multi-tap reads a mono sum of the input; the tap pan places each tap.
- Tap filters use frequency only (no filter gain). A tap whose gain is at or below -59.9 dB is off, and so is the
  feedback tap.
- `outGain` is limited to +12 dB so that the test bound of the fuzz check holds. `mono` sums the input and
  averages the output.
- Tail length reported to the host: 8 s.

## Tests (`tests/delay_tests.cpp`, at 44.1 and 96 kHz)

First repeat at `time` (+-1 sample) unsynced and synced from a mock playhead; feedback 100 % and 110 % bounded for
60 s of noise; multi-tap positions, pan and gain; snap and feedback tap; mix 0 is a null; ping-pong, freeze, duck,
multiband, characters and filters, modulation, parameter ids, tap tempo, presets; shared fuzz / state round trip /
mono / bypass / latency / translations / parameter text / editor checks.

## Reverse

In Single and Ping-pong the delay line is read backwards by two grains half a length apart under sin^2 windows (they add
up to one); the length is the delay time or the synced division (R time in ping-pong uses `offset`), so a sound comes back
mirrored 0 .. 2 lengths later, one length on average. Feedback, filters, character, modulation, width and ducking act as
usual; the fed back signal is the reversed one, so successive repeats alternate direction. A change of length or of the
switch is cross faded over 30 ms (the engine does not glide the reverse length). Freeze with reverse: the loop keeps
recirculating forwards, untouched, and the output plays it backwards once per period. With `reverse` off the output is
identical to the previous version. The delay lines are twice as long as before. No factory preset was added.

Reverse tests: a chirp comes back mirrored at the set and the synced time (against the two-grain definition), a ramp
comes back falling, feedback bounded, freeze, click free switching, the other engines unaffected.
