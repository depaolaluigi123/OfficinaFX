**English** | [Italiano](SPEC-it.md)

# Officina Headphones Speaker Sim (`Ohph`)

Listening aid: makes headphones resemble two loudspeakers in front of you. Remove it or bypass it before exporting or bouncing (a reminder is shown in the window).

## Parameters

Ids in `src/HeadphonesSpeakerSimIds.h`. Defaults in brackets.

- `angle` 20..90 deg [60]: angle between the two speakers.
- `distance` 0.5..4 m [1.5]: speaker distance (it sets the level of the room reflections).
- `room` 0..100 % [20]: early reflections.
- `headSize` 7..11 cm [8.75]: head radius.
- `bassTone` -6..+6 dB [0]: low shelf at 120 Hz (Q 0.707) on the processed signal.
- `amount` 0..100 % [100]: blend with the dry signal; 0 is an exact null.
- `check`: Stereo / Mono / Sides [Stereo]: Mono = mid only, Sides = side only as (S, -S). Applied before everything else, so the dry signal is also checked.
- `outGain` -24..+24 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input and output L/R.

## DSP

Latency 0. State in double, all parameters smoothed (about 20 ms), control values refreshed every 16 samples counted from the start of the stream (results do not depend on the block size).

Mid/side: M = (L+R)/2, S = (L-R)/2. With theta = angle/2, a = headSize/100, c = 343 m/s:
- Head shadow at an ear for incidence b: `H_b(s) = (1 + alpha(b) s/(2 w0)) / (1 + s/(2 w0))`, `w0 = c/a`, `alpha(b) = 1.05 + 0.95 cos(1.2 b deg)`; near ear b = 90 - theta, far ear b = 90 + theta. Bilinear transform without pre-warping.
- Interaural delay `itd = a/c (theta + sin theta)`, fractional, all-pass interpolation, glides when changed.
- `Rr = 0.85 (Hfar/Hnear) z^-itd` (a first-order filter: the common pole cancels). A left-only source gives near = 1/(1+Rr), far = Rr/(1+Rr): the mid passes unchanged and the side is filtered by (1-Rr)/(1+Rr), computed as `y = S - Rr (S + y)` (stable since |Rr| <= 0.85).

Room: 6 first-order image sources per speaker of a rectangular room (7 m wide, 5 m ahead and 2.4 m behind the listener, 1.2 m below and 1.6 m above the ears), delays 3..25 ms after the direct sound (at least 0.8 ms apart in order), surface reflection 0.5..0.75, a one-pole low-pass per surface (3..5.5 kHz). Each reflection reaches both ears with a simple interaural delay, level difference and low-pass according to its lateral direction; the right speaker is the exact mirror of the left one. The reflections are high-passed at 200 Hz (below it they would all add in phase and only boost the bass). Their energy is `E = 0.15 * room * d/(d+1)` of the direct energy and the processed signal is scaled by `1/sqrt(1+E)`, so the level change on pink noise stays below 1 dB (measured 0.2 dB, centred and uncorrelated noise).

Order: check, crossfeed and room, bass shelf (processed signal only), blend with the dry check output, output gain, clamp at +-32. Non-finite input is replaced by 0; a non-finite internal value resets the state.

## Known limits

- With uncorrelated stereo material the far-ear filter boosts the side around 1-3 kHz and removes it at low frequencies: the level can change by a fraction of a dB on wideband material (measured -0.2 dB on pink noise).
- The measured interaural delay of a 5 kHz click is 3.5..9 % above the formula (the head shadow adds some group delay).
- The model is a simple spherical head, not an individual measurement.
