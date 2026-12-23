**English** | [Italiano](SPEC-it.md)

# Officina Lo-Fi (`Odeg`)

Lo-fi degradation. VST3 category Fx|Distortion, stereo, no latency. Per sample and channel the processed path is: `inGain` (-24...+24 dB) -> `saturation` (0-100 %, `tanh(g x) / tanh(g)` with g = 1 + 9 x amount) -> `lpPre` (4th-order low-pass, off at 20 kHz) -> sample-rate reduction -> bit-depth reduction -> `lpPost` (4th-order low-pass, off at 20 kHz).

**Sample rate** (`sampleRate`, 200 Hz...192 kHz, log): sample-and-hold decimation with a phase accumulator advancing `rate / fs` per sample; it is bypassed when the value is at or above the host rate. `aliasing` Raw keeps the aliases; Filtered first applies a 4th-order low-pass at 0.45 x rate. `jitter` (0-100 %) randomises the accumulator step by up to +/-80 % (the same random value for both channels). `linkResampler` makes the post low-pass follow the reduced rate (cut-off = min(`lpPost`, 0.45 x rate)).

**Bit depth** (`bitDepth`, 1-24, fractional allowed): mid-tread rounding of the clamped signal to M = max(1, 2^(bits-1) - 1) steps per side, so there are 2M + 1 levels (15 at 4 bit) and silence stays silent; at 24 bit (>= 23.99) the stage is bypassed. The signal is clamped to +/-1 before rounding.

`power` (0-100 %) scales the wet amount together with `mix` (wet fraction = mix x power); `outGain` -24...+12 dB. With bit depth 24, rate = host rate, saturation 0 and filters off, the output is an exact null against the input. Parameter ids are in `src/LoFiIds.h`; all plugins also have `mono` and host `bypass`.

Tests (`tests/`, 44.1 and 96 kHz): shared checks; null below -120 dB for the neutral settings; 4-bit output has at most 16 (and at least 10) distinct levels per channel; rate = fs/10 gives 90 % +/- 2 % equal consecutive samples; Filtered aliasing lowers a 9 kHz tone at 8 kHz rate by more than 20 dB (theory: about 32 dB); jitter changes the hold pattern; input gain +6 dB gives +6 dB; saturation stays within full scale; mix 0 and power 0 give the dry signal. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
