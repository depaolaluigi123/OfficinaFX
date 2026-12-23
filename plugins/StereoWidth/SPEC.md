**English** | [Italiano](SPEC-it.md)

# Officina Stereo Width (`Oste`, Fx|Spatial)

Stereo image tool: M/S matrix, width, rotation, asymmetry, low-band width, multiband Haas spreader and bass mono in one
plugin. Stereo in/out, with the suite-wide `mono` and `bypass` parameters. No latency. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `inputFormat`, `outputFormat` | L/R, M/S | L/R | M/S in: channel 1 = mid, channel 2 = side (M=(L+R)/2, S=(L-R)/2) |
| `mode` | Width, Low width, Haas spread | Width | enables the low-band width or the spreader stage |
| `gain` | -24 .. +24 dB | 0 | input trim |
| `width` | 0 .. 300 % | 100 | scales the side signal |
| `rotation` | -45 .. +45 deg | 0 | rotates the mid/side vector |
| `asymmetry` | -100 .. +100 % | 0 | adds `a * mid` to the side, then scales by 1/(1+abs(a)): moves the centre, side content unchanged |
| `swapLR`, `invL`, `invR` | bool | off | applied after the input gain (invert first, then swap) |
| `midGain`, `sideGain` | -50 .. +50 dB | 0 | |
| `midMute`, `sideMute` | bool | off | silence the mid or the side completely (gain 0, smoothed like the gain) |
| `shuffle` | 0 .. 300 % | 100 | side below `shuffleFreq` scaled by this (100 = neutral); Low width mode |
| `shuffleFreq` | 100 .. 1000 Hz | 400 | 2nd-order Butterworth split |
| `bassTrim` | -6 .. +6 dB | 0 | mid level below `shuffleFreq`, compensates the shuffle |
| `spreadLow/Mid/High` | 0 .. 100 % | 50 | Haas spread amount per band (split at 250 Hz and 2.5 kHz, 4th-order LR) |
| `mix` | 0 .. 100 % | 0 | Haas spread amount; only active in Haas spread mode |
| `monoBelow` | Off (0), 20 .. 300 Hz | Off | side high-passed (8th-order Butterworth) |

## Behaviour

- Order: input decode, gain, invert, swap, mid/side split, mid/side gain and width, low-band width (mode), Haas spread (mode),
  asymmetry, rotation, bass mono, output encode, safety bound at +/-30 dBFS, mono.
- Haas spread: the mid signal is split into three bands; each band feeds 16 decorrelated taps between 1 and 30 ms
  (golden-ratio spaced), alternate taps add with opposite signs to the side only. The mid signal is never changed,
  so the mono sum is preserved.
- Editor: goniometer, correlation bar and a measured width readout (side/mid amplitude ratio of the output).

## Tests (44.1 and 96 kHz)

Default is a null (< -110 dB); width 0 gives L == R; M/S encode then decode is a null; `monoBelow` 150 Hz removes
60 Hz side content (>= 40 dB, theory -63.7 dB) and keeps 1 kHz; shuffle 200 % gives +6 dB side at 50 Hz and 0 dB at
5 kHz (+/- 0.1 dB); Haas spread keeps (L+R)/2 within -80 dB and gives L/R correlation < 0.9; mid mute leaves only the side (L == -R) and side mute gives L == R; side gain -50 dB lowers the side by 50 dB (+/- 0.1 dB); rotation and asymmetry
move the centre; swap/invert; the shared checks (fuzz, state, mono, bypass, translations, parameter text, presets, editor).
