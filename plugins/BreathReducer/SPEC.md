**English** | [Italiano](SPEC-it.md)

# Officina Breath Reducer (`Odbr`)

Automatic breath reduction for vocal tracks. VST3 category Fx|Restoration, stereo, fixed 20 ms lookahead (reported as latency, compensated on host bypass). One linked gain for both channels. GPLv3, original code from public techniques.

**Detection.** Every 5 ms the last 25 ms of the mono sum are analysed: RMS level, zero-crossing rate and voicing (peak of the normalised autocorrelation of a copy decimated to about 8 kHz, lags 2.5-12.5 ms). A frame is a breath when it is not silent (above -80 dB), its level is below `energyThreshold` (default -35 dB, frames at or above it are always voice), its voicing is below 0.55 and its score `0.6 x (1 - voicing / 0.6) + 0.4 x min(1, crossings per second / 3000)` reaches `0.3 + 0.6 x breathThreshold`. Two consecutive breath frames are needed to start a reduction.

**Gain.** The target gain is `reduction` (0 to -40 dB, default -12) during a breath and 0 dB otherwise; the gain moves in the dB domain with `fadeIn` towards the reduction and `fadeOut` back to unity (1-100 ms; the time quoted is the time to reach 90 % of the move). `roomTone` (-80 dB = off to 0 dB) adds noise to the reduced regions in proportion to the removed gain: a two-band noise (below and above 500 Hz) whose band levels are the slowly rising minimum of the input band levels, scaled by `roomTone`. `monitor`: Output; Breaths only (the removed share of the input); Voice only (the rest); the two monitors add up to the delayed input.

Defaults reduce breaths by 12 dB with no room tone; material above the energy threshold is passed bit-exactly. Parameter ids are in `src/BreathReducerIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; a synthetic voice (8 harmonics, -20 dB) is bit-exact (null -100 dB or better); band-limited noise at -45 dB between voice segments is reduced by at least `reduction` - 3 dB (-18 dB set, 15 dB required) and the voice after it returns to unity (null -60 dB); programme-like material (glide, 6 harmonics, light noise) passes at defaults with null -60 dB or better; with `roomTone` 0 dB the level in the reduced region stays within -5 to +1 dB of the original (learned floor between 0.85 and 1 of the true level gives -2.5 to -1.1 dB); breaths-only plus voice-only equals the delayed input; latency is 20 ms and matches an impulse.
