**English** | [Italiano](SPEC-it.md)

# Officina Spectrum Analyzer (`Oana`, Fx|Analyzer)

Transparent analysis plugin: spectrum, stereo position and level meters. Stereo in/out with the suite-wide `mono` and
`bypass` parameters. No latency. Original DSP from public techniques.

## Audio path
The audio passes through bit-exact. The only changes are: non-finite samples become 0, and the suite-wide `mono`
switch sums L and R. The audio thread measures levels and copies the input into a lock-free FIFO; all FFT work is done
by the GUI thread (the editor timer), so a closed editor costs almost nothing.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `view` | Spectrum, Stereo field, Meters | Spectrum | selected tab |
| `bands` | FFT line, 1/1 oct, 1/3 oct, 1/6 oct | 1/3 oct | bands sum the bin power and are drawn as steps |
| `detector` | Peak, RMS | RMS | Peak = last FFT frame, RMS = running average |
| `weighting` | Flat, A, C, Pink tilt | Flat | A and C from the public IEC 61672 formulae; pink tilt = +3 dB/octave around 1 kHz |
| `source` | Stereo, Left, Right, Mid, Side | Stereo | Stereo draws L (filled) and R (dim) together; Mid = (L+R)/2, Side = (L-R)/2 |
| `response` | Slow, Medium, Fast | Medium | averaging 0.93 / 0.8 / 0.5 per frame |
| `resolution` | Low, Medium, High, Max | Medium | FFT 2048 / 4096 / 8192 / 16384, Hann, 50 % overlap |
| `hold` | bool | off | max-hold curve (no decay); the Clear button resets it |
| `freeze` | bool | off | stops updating the drawn curves |

## Views
- Spectrum: log-frequency curve, 0 dB = full-scale sine at its bin.
- Stereo field: for each third-octave band a dot whose angle is the left/right energy balance and whose radius is the level
  (-80 .. 0 dB); next to it a goniometer and the correlation bar.
- Meters: sample peak with hold, 300 ms RMS, 4x-oversampled true peak, correlation (300 ms), balance from the RMS levels.

## Presets
Default, Third Octave RTA, Pink Noise Tuning, Fine FFT, Fast Peaks, Mid and Side, Stereo Position, Level Meters.

## Tests
Shared checks plus: bit-exact pass-through; 1 kHz sine peak bin within +-1 bin at all four resolutions and level within
the 1.5 dB scalloping bound; mid/side analysers; correlation +1 for identical and -1 for inverted channels (+-0.001);
peak, RMS, true-peak and balance values; A/C/pink weighting against the published values; banding; stereo position
-1 for a left-only tone and 0 for identical channels. All at 44.1 and 96 kHz.
