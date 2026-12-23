**English** | [Italiano](SPEC-it.md)

# Officina Loudness Waveshaper (`Olsh`)

Loudness and density enhancer: a static odd polynomial waveshaper that raises the perceived level without audible limiting.

Transfer `y = (1 - e) x + e s(x)` with `e` = effect and `s` a monotonic odd polynomial with `s(0) = 0`, `s(1) = 1` and slope between 1.25 and 1.875 at 0. The `curve` control morphs `s` from a strong low-level lift (-50) through a rounder curve (0) to a gentle one that only rounds the peaks (+50). Inside [-1, 1] the transfer is monotonic and |y| <= 1. The shaper runs at 4x oversampling; only its difference from the input is oversampled and filtered, while the linear part goes through a plain delay equal to the reported latency, so effect 0 (or the effect switch off) is an exact null. With `bandSplit` the signal is split at 250 Hz and 3 kHz and each band is shaped separately (the linear part stays the original signal). `clip0dB` hard-clips the final output at 0 dBFS (after the output gain).

Parameter ids are in `src/LoudnessWaveshaperIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
