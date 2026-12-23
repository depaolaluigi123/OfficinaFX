**English** | [Italiano](SPEC-it.md)

# Officina Auto Level (`Orid`)

Automatic level control: it moves its own fader so that the RMS level follows a target, inside a minimum and maximum range, and holds the fader while the signal is below the sensitivity threshold (silence, breaths).

Detector: mono sum, 100 ms RMS (Bass mode: 150 Hz low-pass and a spill reject that never lets the fast level exceed the 500 ms level by more than 6 dB). Idle threshold (10 ms RMS detector) = -70 dB + 0.5 dB per sensitivity percent. Optional sidechain (music bus): target rises by `musicSensitivity` x (music level - target), at most 12 dB. Fader speed: time constant 1.5 s / 0.6 s / 0.2 s. With `write` on, the fader value is also written to the automatable `riderGain` parameter so the host can record it (the audio thread only publishes the value through an atomic; a 30 Hz message-thread timer writes it to the host inside begin/end change gestures, the gesture closing after about 0.2 s without changes).

Parameter ids are in `src/AutoLevelIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

Recording the fader: enable `write`, put the track in a write mode (Touch, Latch or Write) and play. While the transport runs the gesture stays open, so steady gains are recorded too. Some hosts record changes made by a plugin only while its window is open. The recorded curve documents the fader; it does not drive the gain on playback.
