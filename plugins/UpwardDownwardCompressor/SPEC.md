**English** | [Italiano](SPEC-it.md)

# Officina Upward Downward Compressor (`Olev`)

Low-level lifter, high-level compressor, optional slow leveling and gate guard, followed by a peak limiter: it makes quiet material louder and evens out the level.

Chain: gate guard, slow leveling AGC (RMS target -18 dB, +-12 dB, three speeds), upward compressor (boost up to 24 dB at 100 %, never below the gate threshold), downward compressor (ratio 1:1 to 10:1 with the amount), output gain, peak limiter at the ceiling (the output never exceeds it). Levels are RMS values (50 ms window).

Parameter ids are in `src/UpwardDownwardCompressorIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
