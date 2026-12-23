**English** | [Italiano](SPEC-it.md)

# Officina Stereo Router (`Osrt`, Fx|Spatial)

Channel router: choose how much of the left input goes to the left and right outputs, and the same for the right
input. Stereo in/out, with the suite-wide `mono` and `bypass` parameters. No latency. Original DSP.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `leftToLeft` | 0 .. 100 % | 100 | left input to left output |
| `leftToRight` | 0 .. 100 % | 0 | left input to right output |
| `rightToLeft` | 0 .. 100 % | 0 | right input to left output |
| `rightToRight` | 0 .. 100 % | 100 | right input to right output |
| `outGain` | -24 .. +12 dB | 0 | output trim |
| `invertLeft`, `invertRight` | bool | off | polarity of the left / right output, after the gain and the mono fold |

## Behaviour

- Linear amplitude (percent / 100): `outL = L * LL + R * RL`, `outR = L * LR + R * RR`, then the output gain.
  Levels add in amplitude, so 100 % on two paths into the same output can exceed full scale.
- The polarity switches glide through zero over 20 ms, so switching them does not click.
- The four levels and the gain are smoothed over 20 ms (one-pole, per sample); at start-up they snap to their values.
- Non-finite input is read as 0; the output is limited to +/-32 (about +30 dBFS).
- Mono: the input is summed to mono first and the output is centred ((outL + outR) / 2), whatever the routing.
- Defaults (100, 0, 0, 100, 0 dB) leave every sample unchanged.
- Editor (640 x 330): sliders (not knobs) in the panels "Left input", "Right input" and "Output", plus IN and OUT meters.
  Right click on a slider types the value, double click restores the default, Ctrl+drag is fine.

## Factory presets

Default; Swap Channels (0, 100, 100, 0); Mono (50 each); Gentle Crossfeed (85, 15, 15, 85); Headphone Crossfeed
(70, 30, 30, 70); Left To Both (100, 100, 0, 0); Right To Both (0, 0, 100, 100); Right Leans Left (100, 0, 30, 70).

## Tests (44.1 and 96 kHz)

Default is an exact null; each of the four paths alone carries the right input to the right output at the right
level (different sines on L and R); swap; 30 % is -10.46 dB; 50 % on all paths gives (L+R)/2; output gain; +/-32
limit; no clicks when levels or gain jump; latency 0; the shared checks (fuzz, state, mono also with asymmetric
routing, bypass, latency, translations, parameter text, presets, editor).
