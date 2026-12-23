**English** | [Italiano](SPEC-it.md)

# Officina Single Knob FX (`Osfx`)

Eight single-control processors in one plugin. VST3 category Fx|Other, stereo, no latency. `type` selects the processor; `knob` (0-10, default 0) is the single main control, drawn big in the GUI, plus at most two small controls that are shown only for the types that use them. At `knob` 0 every type is transparent (null below -80 dB); Filter Sweep, whose knob is bipolar, is transparent at its centre (`knob` 5). The knob is smoothed (20 ms); on a type change the state is reset and the knob jumps to its value. Coefficients are refreshed every 16 samples. Everything is original code from public techniques, written for this plugin (the compressor and limiter are compact engines of the same family as Smooth Compressor and Limiter, not shared code).

| type | what the knob does | extras |
|---|---|---|
| Bright | high shelf at 5 kHz (+0.6 dB per step), 3 kHz presence bell (+0.3 dB per step) and a gentle harmonic excitation of content above 4 kHz | - |
| Saturation | tube-like saturation: `tanh(g x + 0.15)` with g = 1 + 0.8 x knob, DC-blocked, blended in by knob/10, with a tone tilt (+0.2 dB per step at 300 Hz, -0.2 dB at 3 kHz) | - |
| Sweep | knob 0 = 4th-order low-pass at 80 Hz, 5 = off, 10 = 4th-order high-pass at 8 kHz (exponential sweep, crossfaded in over the first 4 % around the centre) | `resonance` (Q 0.7-7.7) |
| Limiter | input gain +1.2 dB per step (up to +12 dB) into a stereo-linked peak limiter (0.3 ms attack, 80 ms release) with a hard 0.966 (-0.3 dB) ceiling | - |
| Weight | low shelf at 100 Hz (+0.8 dB per step), harmonics of the content below 120 Hz and an octave-down flip-flop sub-harmonic (low-passed at 80 Hz) | - |
| Squeeze | compressor with an automatic threshold (3 s average of the input level minus 4 dB), ratio 1:1-6:1, 15 ms attack / 120 ms release on the gain reduction in dB, make-up +0.35 dB per step | `input` (-12...+12 dB) |
| Pump | tempo-synced ducking, gain `1 - 0.95 x knob/10 x (1 - phase)^3` per cycle, 1 ms smoothing; follows the host position when playing, otherwise free-runs at the host tempo (120 bpm when unknown) | `offset` (0-100 % of the cycle), `rate` (1/4, 1/8, 1/2, 1 bar) |
| Space | 8-line feedback delay network (Householder matrix, 30-73 ms lines at 44.1 kHz, RT60 1.1 s, damped), wet amount up to 1.4 x knob/10, dry reduced by up to 25 % | - |

Parameter ids are in `src/SingleKnobFXIds.h`; all plugins also have `mono` and host `bypass`. Tests (`tests/`, 44.1 and 96 kHz): shared checks; knob 0 null below -80 dB for every type (Sweep at its centre); Bright +4 dB at 10 kHz and flat at 200 Hz; Saturate third harmonic above -40 dB; Sweep attenuation more than 40 dB at both ends; Loud +12 dB gain and output never above 0.9661; Weight above +4 dB at 60 Hz; Squeeze shrinks a 20 dB level step to below 17 dB; Pump dip/recovery of more than 15 dB at every cycle start for all four rates with a mock transport at 120 bpm (periods 0.5, 0.25, 1 and 2 s); Space tail above -60 dB (none at knob 0). GUI texts are English/Italian. Licence: GPLv3.
