**English** | [Italiano](SPEC-it.md)

# Officina Parallel Harmonics (`Ohar`)

Two parallel harmonic generators, **High** (for the highs) and **Low** (for the lows). VST3 category Fx|Other, stereo. The generators run at 2x oversampling (IIR half-band); the dry signal goes through a plain delay equal to the reported latency and the generated harmonics are added to it, so `mix` 0 is an exact null.

Per generator: a **4-band pre-EQ** (`edgeBn*` / `bodyBn*`, n = 1-4: type Off / Peak / Low shelf / High shelf / Low-pass / High-pass, frequency 20 Hz-20 kHz, gain +-18 dB for Peak and shelves, Q 0.3-10; RBJ biquads) selects what feeds the generator; `eqBypass` feeds both with the full-range input. `send` (0-36 dB) is the drive of a tanh stage u = tanh(g x). `harmonicsMode` combines powers of u: Even = u^2 (even harmonics only), Odd = u^3 (odd only), Balanced = 0.7 u^2 + 0.7 u^3, Full = 0.5 u^2 + 0.5 u^3 + 0.35 u^4 + 0.35 u^5. The result is DC-blocked (20 Hz) and scaled by `return` (-inf...+12 dB). Edge and Body are summed.

**Tape** (`tapeSpeed`: Off / Low / Medium / High; `tapeDepth` 0-100 %): applied to the summed generated signal only. A light amplitude modulation (+-5 % x depth, wow 0.8 / 0.5 / 0.3 Hz plus flutter 5 / 7 / 9 Hz), a saturation tanh(k y)/k with k = 1 + 2 x depth and a 2nd-order low-pass (8 / 14 / 19 kHz).

`mix` (0-100 %) scales the generated signal added to the dry; `outGain` (-24...+12 dB) is the final gain. Output is limited to +-16 and always finite.

Parameter ids are in `src/ParallelHarmonicsIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz: shared checks plus null at mix 0 (tape off and on), Even mode 2nd harmonic >= 3rd + 30 dB, Odd mode the opposite (1 kHz sine), pre-EQ gating of the generator, tape stage bounded. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
