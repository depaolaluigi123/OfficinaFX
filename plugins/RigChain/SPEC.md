<details open>
<summary><b>EN English</b></summary>

# Officina Rig Chain (`Orig`)

**For electric guitar and bass.** A complete rig in one plugin: up to 16 pedals before the amp (8 places unless you choose more), an amp (neural model), up to 16 pedals in the send / return, a cabinet. With nothing loaded the output is bit-identical to the input. Output peaks above +24 dBFS are bent so that they never pass +30 dBFS.

The pedals work with both instruments. Bass Drive is made for bass (the clean low end stays under the distortion), Acoustic Sim for electric guitar. The pedals that follow the note (Harmonizer, Guitar Synth, Feedback) reach the low E of a 4-string bass (41 Hz), not the low B of a 5-string (31 Hz).

## Chain

input -> `pre1`..`pre16` -> amp -> `loop1`..`loop16` -> cabinet -> output

Each section shows 8 to 16 places (8 by default, chosen with its PLACES button). Every pedal takes one place, the Guitar Synth, the two graphic EQ pedals and the Rotary two. A smaller number than the pedals need is refused with a notice that asks to remove some first.

## Parameters

Ids in `src/RigChainIds.h`. Defaults in brackets.

- For every place `<s>` (`pre1`..`pre16`, `loop1`..`loop16`): `<s>.type` [Empty], `<s>.on` [on], `<s>.k1`..`<s>.k26` 0..1 [0.5; an inserted pedal gets the defaults of its type]. The meaning of the knobs depends on the type (table below, `src/PedalDefs.cpp`). The order of the types is part of saved sessions: new types are only appended.
- Amp: `ampOn` [on], `ampGain` 0..10 [5], `ampEqOn` [off], `ampBass`, `ampMid`, `ampTreble` (used only with `ampEqOn`; off is flat), `ampLevel` -20..+20 dB [0].
- Plus `mono` and the host `bypass`.
- State properties (not parameters, never touched by presets): `pre_places`, `loop_places`, `pre1_nam` .. `loop16_nam`, `amp_nam`, `cab_file` with the full file paths, `editor_width`, `editor_height`. A missing file stays set and is shown as missing.

Inserting a pedal in the editor switches it on and sets its default knobs. Host automation of a type does not change the knobs.

## Pedals

| Type | Knobs |
|---|---|
| Tuner | Reference 430..450 Hz [440], Mute [Off] |
| Noise Gate | Threshold -80..-20 dB [-55], Release 20..500 ms |
| Compressor | Sustain, Attack 1..50 ms, Tone, Level |
| Boost | Boost 0..24 dB [6], Tone |
| Overdrive | Drive, Tone, Level. Full range |
| Distortion | Drive, Contour, Tone, Level |
| Fuzz | Fuzz, Tone, Level |
| Wah | Mode Manual / Auto / LFO, Position, Sens/Rate, Resonance, Voice Modern / Vintage. Modern: peak 350..2200 Hz. Vintage: mid focused and vowel like, 450..1500 Hz with more of the travel around the middle, broader peak, some body below, dark above |
| Octaver | Mode Mono/Poly [Mono], Oct -1, Oct -2, Direct, Oct +1 [0], Oct +2 [0] (the engine of Officina Octaver: in Poly the octaves below work on chords; the octaves above always do) |
| Equalizer | Low, Mid, Mid Freq 200..4000 Hz, High, Level (+-15 dB) |
| Chorus | Rate, Depth, Tone, Mix |
| Flanger | Rate, Depth, Manual, Feedback, Mix |
| Phaser | Rate, Depth, Feedback, Stages 2 / 4 / 6 / 8 [4] (one notch per two stages), Mix |
| Vibe | Speed, Intensity, Mode Chorus / Vibrato, Level |
| Vibrato | Rate, Depth, Shape Sine / Triangle |
| Tremolo | Rate, Depth, Shape, Sync Off / 1/2 / 1/4 / 1/8 / 1/8T / 1/16, Stereo |
| Delay | Two places wide. Time 20..2000 ms, Sync Tap / Host, Feedback, Tone, Mix, Mode Single / Ping-pong / Tape Echo / Drum Echo / Diffuse / Oil Can, Division 1/64 to 8 bars, straight, dotted and triplet [1/4], Character Digital / Analog Drive / Tape Tone / Analog BBD / LoFi (Analog BBD gets darker up to about half a second of delay, then stays as it is), Reverse, Modulation (off), Rate 0.05..10 Hz [0.5], Depth 0..10 ms [2], Mono (off; on: left and right move together, so the mono sum does not flange); TAP button and division menu; menus for Mode and Character. The repeat is the division of the beat given by Time (Tap) or by the host tempo (Host), at most 4 s. Character colours every repeat in Single, Ping-pong and Diffuse (fixed 60 % diffusion) and is disabled in the other three. Reverse (Single and Ping-pong only) plays the repeats backwards, two grains of the delay time, 30 ms cross fade. Modulation is a sine on the read position in every mode, the right channel a quarter cycle ahead. Tape Echo has four playback heads at 1/2, 1, 3/2 and 2 times the repeat time. Drum Echo (magnetic drum) has two record heads, Short and Long [Short], in place of the Character menu, and four playback heads: from the short record head at 1/2, 1, 3/2 and 2 times the repeat time, from the long one at 5/2, 3, 7/2 and 4 times (at most 8 s), 30 ms cross fade between the two. In both, per head Volume 0..100 % [100, 80, 65, 50] and Pan -100..100 [-50, +50, -50, +50; double click = centre], edited in the "Heads" view (a button in the bottom row, only in these two modes; it replaces the menus and the modulation group and closes when the mode changes); in both only the last head feeds the loop, before its volume. Oil Can has two at 1/2 and 1 with a faint charge of the previous turn; its feedback is their mean. In the three machines the tone is applied to what is recorded |
| Reverb | Type Spring / Room / Plate Bright / Plate Neutral / Plate Warm / Plate Dark / Hall / Bloom / Vintage Digital / Chamber / Ambience / Church / Gated / Non-linear / Reverse (menu), Decay, Tone, Mix. Gated and Non-linear are envelopes started by each note: Decay sets the window (0.08..2 s, 0.1..3 s). Reverse: Decay is the length of the swell, 100..1500 ms |
| NAM Pedal | Gain 0..10; Bass, Mid, Treble, Level -20..+20 dB; a `.nam` file |

More pedals, by menu category (type ids follow the order of `PedalType`, after NAM Pedal):

| Type | Knobs |
|---|---|
| **Dynamics** | |
| Limiter | Threshold -40..0 dB [-12], Release 20..1000 ms, Output +-12 dB. Stereo linked, no latency, ceiling at the threshold |
| Multiband Comp | Low, Mid, High (amount, 0 = none), Output +-12 dB. Bands split at 150 Hz and 1.6 kHz, 4:1; flat magnitude at 0 |
| Swell | Attack 20..3000 ms, Sensitivity, Depth |
| Volume | Volume, Minimum -80..0 dB, Taper Audio / Linear. Bit exact at 100 % |
| Transient | Attack, Sustain, Output (+-12 dB). Bit exact at 0 |
| Noise Reducer | Threshold -80..-20 dB [-55], Amount. Expander and a low-pass closing from 12 to 1.5 kHz |
| **Drive** | |
| Treble Booster | Boost, Range (high-pass 1.5 kHz..200 Hz), Level, Type Standard / OC44 (Germanium) / OC71 (Germanium) / BC108 (Silicon) / JFET (Silicon) / MOSFET (Silicon) [Standard]. The types differ in corner, gain, clipping curve, bias movement and top end, at about the same loudness; Standard is the sound of the earlier versions |
| Clear Drive | Gain [0.35], Treble (+-12 dB), Level. A clean full range path with a low, rounded clipper beside it |
| Raw Drive | Drive, Tone (moves a mid emphasis 500 Hz..3.8 kHz), Voice Warm / Bright, Level. Lows driven less than mids |
| Raw Distortion | Drive, Focus 300..4000 Hz, Amount (0 = full range), Level. Hard clipping leaning on one band |
| Sustain Fuzz | Sustain, Tone, Level, Version Delta '70 / Aries '73 / Classic '78 / East '94 (chosen from a menu button left of the footswitch). Two soft clipping stages and a tone network with a dip in the middle; long sustain, no gate |
| Tube Overdrive | Drive, Bass (+-12 dB, 100 Hz), Treble (+-12 dB, 2.5 kHz), Bias (cold and gated .. centred .. hot and compressed), Level, Tube 12AX7 / 12AT7 / 12AY7 / 12AU7 / 5751 / 6SN7 [12AX7]. A softly limited gain stage into a two half triode stage; full range |
| Transistor Fuzz | Fuzz, Bias (starved and gated .. 5 .. towards saturation), Tone, Level, Type AC128 (Germanium) / NKT275 (Germanium) / OC75 (Germanium) / BC108 (Silicon) / BC109 (Silicon) / 2N3904 (Silicon) [AC128]. Two asymmetric stages (three for OC75) whose operating point follows the level; germanium types clean up more as the input drops |
| High Gain | Drive, Low, Mid, Mid Freq 250..2500 Hz, High (+-15 dB), Level. Two clippers, 100 Hz before, 7 kHz after |
| Bass Drive | Drive, Blend, Low, High (+-15 dB), Level. The clean path is delayed like the driven one |
| Octave Fuzz | Fuzz, Octave (full wave rectifier), Tone, Level |
| Preamp | Drive, Bass, Mid, Treble (+-15 dB), Speaker Off / On, Level |
| Bit Crusher | Bits 2..16, Rate 500..48000 Hz, Tone, Mix. Not oversampled |
| Tape | Drive, Wow, Tone, Age (narrower band, no noise), Level |
| Feedback | Drive, Feedback, Pitch Unison / Octave / Fifth, Tone, Level. A tracked sine grows while a note is held |
| **Filter & EQ** | |
| Envelope Filter | Mode Low / Band / High-pass, Direction, Sensitivity, Frequency 80..2000 Hz, Resonance, Mix |
| Vowel Filter | Vowel (o, a, e), Mode Manual / Auto / LFO, Sens/Rate, Mix |
| Step Filter | Pattern, Rate 1/4..1/32, Frequency, Range (up to 4 octaves), Resonance, Mix. 8 steps |
| Graphic EQ | 100, 200, 400, 800 Hz, 1.6, 3.2 kHz (+-15 dB). Bit exact when flat |
| Parametric EQ | Freq 1, Gain 1, Freq 2, Gain 2, Width, Level. Bit exact when flat |
| Acoustic Sim | Body Large / Small / 12-string, Body Level, Top, Level |
| Guitar EQ, Bass EQ | Two places each. Bands 3..10 [7]; a slider and a frequency per band (Auto, or 20..20000 Hz), Level; Band range and Level range +-6..48 dB in steps of 6 [12]. Bells matched to their analog response; bit exact when flat |
| **Pitch** | |
| Pitch Shifter | Semitones -24..+24 (whole steps), Fine +-50 ct, Mix, Tone |
| Harmonizer | Key, Scale Major / Minor / Pentatonic / Harmonic minor, Interval, Mix, Tone |
| Resonator | Root, Chord, Decay, Tone, Mix |
| Guitar Synth | Two places. Sub, Octave, Voice (levels); Wave Sine / Triangle / Saw / Square / Pulse / Organ / Bell / Breath; Sub wave Sine / Triangle / Saw / Square; Shape; Detune (up to +-25 ct, one side each way); Filter 60..12000 Hz, Filter type Low-pass 12 / Low-pass 24 / Band-pass / High-pass, Resonance, Sensitivity (picking opens the filter); Attack 1..2000 ms, Sustain (0 follows the picking, 100 holds while the note lasts), Release 10..3000 ms; Glide 0..500 ms; LFO Rate, LFO Depth, LFO target Pitch / Filter / Shape / Volume; Mix (both at full level at 50 %); Mode Mono / Poly [Mono]; Input Guitar / Bass [Guitar]. Mono plays one note at a time; Poly up to 6 notes (4 with Input Bass) |
| **Modulation** | |
| Rotary | Two places. Speed Brake / Slow / Fast [Slow], named between two arrows (the left one stops at Brake, the right one at Fast); Slow 0.2..2 Hz [0.8], Fast 3..10 Hz [6.7], Spin up and Spin down 0.05..5 s [0.3], Doppler 0..200 % [100], Drive, Balance, Distance, Mix. Speeds and times are those of the horn; the drum turns at 7/8 (slow) or 57/67 (fast) of its speed and takes 13/3 as long to get there |
| Ring Modulator | Frequency 20..4000 Hz, Tone, LFO Rate, LFO Depth, Mix |
| Doubler | Detune 0..25 ct, Delay 5..100 ms, Feedback, Stereo, Mix. Left voice up, right voice down |
| Auto Pan | Rate, Sync, Shape, Width. Constant power; bit exact at width 0 |
| Ensemble | Speed, Depth, Voices 3 / 6, Tone, Mix |
| Slicer | Pattern 1..8 (16 steps), Rate, Depth, Length, Smooth |
| Stereo Widener | Width (50 % = unchanged), Spread, Low Cut. The mono sum never changes |
| **Time** | |
| Multi Delay | Time (last tap), Sync, Taps 2 / 3 / 4 / 6, Pattern Even / Dotted / Rising, Feedback, Mix, Character (as the Delay, on each tap, and on what feeds back), Ping-pong (taps alternate left and right, each trip swaps the sides); TAP |
| Pitch Delay | Time, Sync, Semitones +-12, Feedback, Tone, Mix; TAP |
| Multiband Delay | Two places wide. Bands split at 200 Hz and 2 kHz; per band Time 20..2000 ms [375 / 250 / 125], Feedback [30 %], Level -24 (mute)..+12 dB; Mix [35 %]; per band Sync Off / 1/2 .. 1/16 (at most 2 s); Character; Ping-pong (the middle band starts on the right). Loop gain at most 0.95, soft limit and DC blocker in every loop; mix 0 is exactly dry |
| Shimmer | Decay, Shimmer, Pitch +5th / +Oct / +2 Oct, Tone, Mix |
| Stutter | Length 1/4..1/32, Every 1 bar / 1/2 / 1/4, Decay, Direction, Mix |

## DSP

- Rhythmic pedals (Step Filter, Slicer, Stutter) share `StepClock`: locked to the host position while it plays, otherwise running at the host tempo (120 if there is none).
- Shifting pedals: Pitch Shifter, Harmonizer and Pitch Delay use `ofx_dsp` `PitchShifter` (granular); their shifted voice lags by about 23 ms and fades in 70 ms after a reset, the dry signal is never delayed and the reported latency stays 0. Notes are tracked from 40 Hz (low E of a bass). Doubler, Shimmer and the 12-string body use `GrainShifter` (two heads, no splice alignment: the output lines sit within a few tens of hertz of the exact pitch).
- The Guitar Synth waves are band limited (and run at twice the rate below 80 kHz); a note starts when two pitch analyses agree, typically 25 ms after it is played (45..60 ms on the low strings of a bass); the Harmonizer, the Feedbacker, the Mono synth and the divider of the Octaver take the pitch from the same note follower. The upper octave of the Octaver is a bank of 81 band-pass filters that doubles the phase of each band, so chords stay recognisable.
- Graphic EQ pedals: default frequencies are octave spaced for the usual guitar set (7 bands, 100 Hz .. 6.4 kHz) and follow the bass set (50 Hz .. 10 kHz) for Bass EQ. The Q of a bell follows the distance to its neighbours. With irregular or very dense sets the sum of equal boosts ripples (about 2..3 dB with 8..10 guitar bands, more for Bass EQ). Changing the number of bands keeps the curve and sets the frequencies back to Auto.
- Guitar Synth, Poly: notes come from `ofx_dsp` `PolyPitchDetector` (look ahead 30 ms guitar, 40 ms bass), each voice has its own oscillators, filter and envelope; the dry signal is not delayed. In Mono the polyphonic detector does not run. Input sets the range of the Mono detector (Guitar from 70 Hz, Bass from 40 Hz).
- Of the added pedals only Transistor Fuzz, Tube Overdrive, Treble Booster, Clear Drive, Raw Drive, Raw Distortion, Sustain Fuzz, High Gain, Bass Drive, Octave Fuzz, Preamp and Tape are 4x oversampled and report a latency.
- Pedals are small classes (`src/Pedal.h`). Overdrive, distortion and fuzz run 4x oversampled. Overdrive is a soft clipper after a 720 Hz high-pass, in parallel with the clean signal, then a 24 dB/oct low-pass; distortion is a hard clipper with a mid contour; fuzz is two asymmetric stages with a light gate.
- Each place is hosted by `PedalSlot`: a new type is built on a helper thread and swapped in without locks (at once when rendering offline), with a 10 ms fade out and in through silence. Switching off cross-fades in 10 ms to the dry signal delayed by the pedal latency; a switched off pedal is not processed and is reset (20 ms warm-up) when it comes back.
- Amp and NAM pedal: gain, model (`ofx_rig` `NamSlot`), 5 Hz high-pass against constant offsets, three band tone stack, level. Every place has its own file.
- Cabinet: `.nam` goes to a model slot, `wav aif aiff flac ogg` to the impulse response slot (`IrSlot`).

## Latency

The sum of the drive pedals (oversampler), the models running at another rate than the host (resampling) and the cabinet model. It does not depend on any on/off switch. It is updated while running when a type or a file changes (checked 10 times a second and when a file has loaded).

## Editor

1120x720 for a new instance; the window resizes freely (840x540 to 4160x1440). The scale is the smaller of width / 1120 and height / 720; width left over widens the two pedal sections and the amp, up to 2080 (all 16 places in view without scrolling), and anything beyond is margin. The window never resizes by itself; its size is kept with the session (not a parameter, not part of presets). Three rows: before the amp, amp, send / return with the cabinet. A "+" box opens the menu by category. Right click on a pedal: move left or right, move to the other section, replace, remove. Pedals can be dragged between places and sections. A row with more places than fit scrolls, and follows a pedal being dragged. PLACES beside each row chooses 8..16. The amp has an EQ switch (off by default, its knobs dimmed). The Guitar Synth box is two places wide, and so is the Rotary box: the five motor knobs above, Drive, Balance, Distance and Mix below them, then the speed with its arrows. The Delay box is two places wide: Time, Feedback, Tone and Mix above; Mode, Character and Reverse at the left and the Modulation group at the right; the division menu and Sync left of the footswitch, TAP on the right. The Multiband Delay box is two places wide too. Treble Booster, Transistor Fuzz and Tube Overdrive have a button for the transistor or tube left of the footswitch. The graphic EQ pedals show their sliders with the frequencies below; a frequency is changed by dragging, the wheel or typing, and set to Auto by a double click. Every menu stays inside the window.

## Presets

Default (empty), Blues Drive, Ambient Clean, Funk. No files.

## Tests

`tests/`, run at 44.1 and 96 kHz: bit-exact empty chain, laws, files (missing, invalid, wrong type, state round trip), insert / remove / move, latency against an impulse and bypass, live latency, type changes under processing, fuzz, state, mono, reset, block sizes, translations, parameter texts, presets, editor, CPU of a full chain, and measurements of every pedal family (gain and harmonics of the drives, gate, compressor ratio, EQ bands, wah peak, delay times, vibrato and chorus excursion, phaser notches, tremolo rate, tuner, octaver (one physical check for each added pedal in `tests/pedal_new_tests.cpp`; `eq_tests.cpp`, `character_tests.cpp` and `poly_tests.cpp` for the graphic EQ, the transistor and tube types and the Poly mode, with loudness at default settings and CPU per pedal)). The test models are written by the tests themselves.

## Known limits

- Moving a NAM pedal reloads its file at the new place: for a moment that place passes the signal unchanged.
- A change of pedal type passes through a short silence.
- The delay and reverb tails are cut when the pedal is switched off.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Rig Chain (`Orig`)

**Per chitarra elettrica e basso.** Una catena completa in un solo plugin: fino a 16 pedali prima dell'ampli (8 posti se non ne scegli di più), un ampli (modello neurale), fino a 16 pedali in mandata / ritorno, una cassa. Senza nulla di caricato l'uscita è identica bit per bit all'ingresso. I picchi in uscita oltre +24 dBFS vengono piegati in modo da non superare mai +30 dBFS.

I pedali funzionano con entrambi gli strumenti. Drive per basso è fatto per il basso (le basse pulite restano sotto la distorsione), Sim. acustica per la chitarra elettrica. I pedali che seguono la nota (Armonizzatore, Synth chitarra, Feedback) arrivano al Mi basso di un basso a 4 corde (41 Hz), non al Si di un 5 corde (31 Hz).

## Catena

ingresso -> `pre1`..`pre16` -> ampli -> `loop1`..`loop16` -> cassa -> uscita

Ogni sezione mostra da 8 a 16 posti (8 di default, si scelgono con il pulsante POSTI). Ogni pedale occupa un posto, il Synth chitarra, i due EQ grafici e il Rotante due. Un numero più basso di quello che serve ai pedali viene rifiutato con un avviso che invita a rimuoverne prima qualcuno.

## Parametri

Id in `src/RigChainIds.h`. Valori predefiniti tra parentesi quadre.

- Per ogni posto `<s>` (`pre1`..`pre16`, `loop1`..`loop16`): `<s>.type` [Vuoto], `<s>.on` [acceso], `<s>.k1`..`<s>.k26` 0..1 [0,5; un pedale inserito prende i valori predefiniti del suo tipo]. Il significato delle manopole dipende dal tipo (tabella sotto, `src/PedalDefs.cpp`). L'ordine dei tipi fa parte delle sessioni salvate: i tipi nuovi si aggiungono solo in coda.
- Ampli: `ampOn` [acceso], `ampGain` 0..10 [5], `ampEqOn` [spento], `ampBass`, `ampMid`, `ampTreble` (usati solo con `ampEqOn`; spento è piatto), `ampLevel` -20..+20 dB [0].
- Più `mono` e il `bypass` dell'host.
- Proprietà dello stato (non parametri, mai toccate dai preset): `pre_places`, `loop_places`, `pre1_nam` .. `loop16_nam`, `amp_nam`, `cab_file` con i percorsi completi dei file, `editor_width`, `editor_height`. Un file mancante resta impostato ed è segnalato come mancante.

Inserendo un pedale dall'editor lo si accende con le manopole predefinite. L'automazione del tipo da parte dell'host non cambia le manopole.

## Pedali

| Tipo | Manopole |
|---|---|
| Accordatore | Diapason 430..450 Hz [440], Muto [No] |
| Noise Gate | Soglia -80..-20 dB [-55], Rilascio 20..500 ms |
| Compressore | Sustain, Attacco 1..50 ms, Tono, Livello |
| Boost | Boost 0..24 dB [6], Tono |
| Overdrive | Drive, Tono, Livello. A banda intera |
| Distorsore | Drive, Contorno, Tono, Livello |
| Fuzz | Fuzz, Tono, Livello |
| Wah | Modo Manuale / Auto / LFO, Posizione, Sensibilità/Velocità, Risonanza, Voce Moderna / Vintage. Moderna: picco 350..2200 Hz. Vintage: concentrata sui medi e vocale, 450..1500 Hz con più corsa al centro, picco più largo, un po' di corpo sotto, scura sopra |
| Octaver | Modo Mono/Poli [Mono], Ott. -1, Ott. -2, Diretto, Ott. +1 [0], Ott. +2 [0] (il motore di Officina Octaver: in Poli le ottave basse seguono gli accordi; le ottave alte lo fanno sempre) |
| Equalizzatore | Bassi, Medi, Frequenza medi 200..4000 Hz, Alti, Livello (+-15 dB) |
| Chorus | Velocità, Profondità, Tono, Mix |
| Flanger | Velocità, Profondità, Manuale, Feedback, Mix |
| Phaser | Velocità, Profondità, Feedback, Stadi 2 / 4 / 6 / 8 [4] (un notch ogni due stadi), Mix |
| Vibe | Velocità, Intensità, Modo Chorus / Vibrato, Livello |
| Vibrato | Velocità, Profondità, Forma Seno / Triangolare |
| Tremolo | Velocità, Profondità, Forma, Sincro No / 1/2 / 1/4 / 1/8 / 1/8T / 1/16, Stereo |
| Delay | Largo due posti. Tempo 20..2000 ms, Sincro Tap / Host, Feedback, Tono, Mix, Modo Singolo / Ping-pong / Eco a nastro / Eco a tamburo / Diffuso / Disco a olio, Suddivisione da 1/64 a 8 battute, intera, puntata e terzinata [1/4], Carattere Digitale / Analog drive / Timbro nastro / Analog BBD / LoFi (Analog BBD si scurisce fino a circa mezzo secondo di ritardo, poi resta com'è), Inverso, Modulazione (spenta), Velocità 0,05..10 Hz [0,5], Profondità 0..10 ms [2], Mono (spento; acceso: sinistra e destra si muovono insieme e la somma in mono non produce flanger); pulsante TAP e menu delle suddivisioni; menu per Modo e Carattere. La ripetizione è la suddivisione del battito dato da Tempo (Tap) o dal tempo dell'host (Host), al massimo 4 s. Il Carattere colora ogni ripetizione in Singolo, Ping-pong e Diffuso (diffusione fissa al 60 %) ed è disattivato negli altri tre. Inverso (solo Singolo e Ping-pong) riproduce le ripetizioni al contrario, due grani lunghi quanto il ritardo, dissolvenza di 30 ms. La modulazione è una sinusoide sul punto di lettura in ogni modo, il canale destro avanti di un quarto di ciclo. Eco a nastro ha quattro testine di lettura a 1/2, 1, 3/2 e 2 volte il tempo di ripetizione. Eco a tamburo (tamburo magnetico) ha due testine di registrazione, Corta e Lunga [Corta], al posto del menu Carattere, e quattro testine di lettura: dalla testina corta a 1/2, 1, 3/2 e 2 volte il tempo di ripetizione, da quella lunga a 5/2, 3, 7/2 e 4 volte (al massimo 8 s), con dissolvenza incrociata di 30 ms tra le due. In entrambi, per ogni testina Volume 0..100 % [100, 80, 65, 50] e Pan -100..100 [-50, +50, -50, +50; doppio clic = centro], nella vista "Testine" (un pulsante nella riga in basso, solo in questi due modi; sostituisce i menu e il gruppo della modulazione e si chiude al cambio di modo); in entrambi rientra nel loop solo l'ultima testina, prima del suo volume. Disco a olio ne ha due a 1/2 e 1 con una debole carica del giro precedente; il suo feedback è la loro media. Nelle tre macchine il tono si applica a ciò che viene registrato |
| Riverbero | Tipo Molla / Stanza / Plate brillante / Plate neutro / Plate caldo / Plate scuro / Sala / Fioritura / Digitale vintage / Camera / Ambiente / Chiesa / Gated / Non lineare / Inverso (menu), Decadimento, Tono, Mix. Gated e Non lineare sono inviluppi attivati da ogni nota: Decadimento stabilisce la finestra (0,08..2 s, 0,1..3 s). Inverso: Decadimento è la durata della crescita, 100..1500 ms |
| Pedale NAM | Guadagno 0..10; Bassi, Medi, Alti, Livello -20..+20 dB; un file `.nam` |

Altri pedali, per categoria del menu (gli id dei tipi seguono l'ordine di `PedalType`, dopo il Pedale NAM):

| Tipo | Manopole |
|---|---|
| **Dinamica** | |
| Limiter | Soglia -40..0 dB [-12], Rilascio 20..1000 ms, Uscita +-12 dB. Stereo collegato, senza latenza, tetto alla soglia |
| Multibanda | Bassi, Medi, Alti (quantità, 0 = nessuna), Uscita +-12 dB. Bande a 150 Hz e 1,6 kHz, 4:1; risposta piatta a 0 |
| Swell | Attacco 20..3000 ms, Sensibilità, Profondità |
| Volume | Volume, Minimo -80..0 dB, Curva Audio / Lineare. Identico bit per bit a 100 % |
| Transienti | Attacco, Sustain, Uscita (+-12 dB). Identico bit per bit a 0 |
| Riduttore rumore | Soglia -80..-20 dB [-55], Quantità. Espansore e passa-basso che si chiude da 12 a 1,5 kHz |
| **Saturazione** | |
| Treble booster | Spinta, Gamma (passa-alto 1,5 kHz..200 Hz), Livello, Tipo Standard / OC44 (Germanio) / OC71 (Germanio) / BC108 (Silicio) / JFET (Silicio) / MOSFET (Silicio) [Standard]. I tipi differiscono per frequenza del taglio, guadagno, curva di clipping, spostamento della polarizzazione e alti, a volume circa uguale; Standard è il suono delle versioni precedenti |
| Drive trasparente | Guadagno [0,35], Alti (+-12 dB), Livello. Un percorso pulito a banda intera con accanto un clipper basso e arrotondato |
| Drive grezzo | Drive, Tono (sposta un'enfasi sui medi 500 Hz..3,8 kHz), Voce Calda / Brillante, Livello. Le basse saturano meno dei medi |
| Distors. grezzo | Drive, Fuoco 300..4000 Hz, Quantità (0 = banda intera), Livello. Clipping duro che pende verso una banda |
| Fuzz sustain | Sustain, Tono, Livello, Versione Delta '70 / Ariete '73 / Classico '78 / Est '94 (la versione si sceglie da un pulsante con menu a sinistra del footswitch). Due stadi di clipping morbido e una rete di tono con un avvallamento sui medi; sustain lungo, senza gate |
| Overdrive a valvola | Drive, Bassi (+-12 dB, 100 Hz), Alti (+-12 dB, 2,5 kHz), Bias (fredda e tagliata .. centrata .. calda e compressa), Livello, Valvola 12AX7 / 12AT7 / 12AY7 / 12AU7 / 5751 / 6SN7 [12AX7]. Uno stadio di guadagno a limitazione morbida dentro uno stadio a triodo con due metà; banda intera |
| Fuzz a transistor | Fuzz, Bias (affamata con gate .. 5 .. verso la saturazione), Tono, Livello, Tipo AC128 (Germanio) / NKT275 (Germanio) / OC75 (Germanio) / BC108 (Silicio) / BC109 (Silicio) / 2N3904 (Silicio) [AC128]. Due stadi asimmetrici (tre per OC75) il cui punto di lavoro segue il livello; i tipi al germanio si puliscono di più quando il segnale cala |
| High gain | Drive, Bassi, Medi, Freq. medi 250..2500 Hz, Alti (+-15 dB), Livello. Due clipper, 100 Hz prima, 7 kHz dopo |
| Drive per basso | Drive, Miscela, Bassi, Alti (+-15 dB), Livello. Il percorso pulito è ritardato come quello saturato |
| Fuzz ottavato | Fuzz, Ottava (raddrizzatore a onda intera), Tono, Livello |
| Preamp | Drive, Bassi, Medi, Acuti (+-15 dB), Cassa No / Sì, Livello |
| Bit crusher | Bit 2..16, Velocità 500..48000 Hz, Tono, Mix. Senza sovracampionamento |
| Nastro | Drive, Wow, Tono, Usura (banda più stretta, senza fruscio), Livello |
| Feedback | Drive, Feedback, Intonazione Unisono / Ottava / Quinta, Tono, Livello. Una sinusoide cresce mentre si tiene una nota |
| **Filtri ed EQ** | |
| Filtro inviluppo | Modo passa basso / banda / alto, Direzione, Sensibilità, Frequenza 80..2000 Hz, Risonanza, Mix |
| Filtro vocale | Vocale (o, a, e), Modo Manuale / Auto / LFO, Sens/Vel., Mix |
| Filtro a passi | Schema, Velocità 1/4..1/32, Frequenza, Gamma (fino a 4 ottave), Risonanza, Mix. 8 passi |
| EQ grafico | 100, 200, 400, 800 Hz, 1,6, 3,2 kHz (+-15 dB). Identico bit per bit se piatto |
| EQ parametrico | Freq. 1, Guad. 1, Freq. 2, Guad. 2, Ampiezza, Livello. Identico bit per bit se piatto |
| Sim. acustica | Cassa Grande / Piccola / 12 corde, Livello cassa, Tavola, Livello |
| EQ chitarra, EQ basso | Due posti ciascuno. Bande 3..10 [7]; per ogni banda un cursore e una frequenza (Auto, oppure 20..20000 Hz), Livello; Escursione delle bande e del livello +-6..48 dB a passi di 6 [12]. Campane adattate alla risposta analogica; bit per bit identico se piatto |
| **Intonazione** | |
| Pitch shifter | Semitoni -24..+24 (interi), Fine +-50 ct, Mix, Tono |
| Armonizzatore | Tonica, Scala maggiore / minore / pentatonica / minore armonica, Intervallo, Mix, Tono |
| Risonatore | Nota base, Accordo, Decadimento, Tono, Mix |
| Synth chitarra | Due posti. Sub, Ottava, Voce (livelli); Onda Seno / Triang. / Dente sega / Quadra / Impulsi / Organo / Campana / Soffio; Onda sub Seno / Triang. / Dente sega / Quadra; Forma; Scordatura (fino a +-25 ct, un lato per parte); Filtro 60..12000 Hz, Tipo filtro Passa basso 12 / Passa basso 24 / Passa banda / Passa alto, Risonanza, Sensibilità (la pennata apre il filtro); Attacco 1..2000 ms, Sustain (0 segue la pennata, 100 tiene finché dura la nota), Rilascio 10..3000 ms; Glide 0..500 ms; Vel. LFO, Prof. LFO, LFO su Intonazione / Filtro / Forma / Volume; Mix (al 50 % entrambi a pieno livello). Modo Mono / Poli [Mono]; Ingresso Chitarra / Basso [Chitarra]. In Mono suona una nota alla volta; in Poli fino a 6 note (4 con Ingresso Basso) |
| **Modulazione** | |
| Rotante | Due posti. Velocità Freno / Lento / Veloce [Lento], scritta tra due frecce (la sinistra si ferma a Freno, la destra a Veloce); Lento 0,2..2 Hz [0,8], Veloce 3..10 Hz [6,7], Avvio e Frenata 0,05..5 s [0,3], Doppler 0..200 % [100], Drive, Bilanciamento, Distanza, Mix. Velocità e tempi sono quelli della tromba; il tamburo gira a 7/8 (lento) o 57/67 (veloce) della sua velocità e impiega 13/3 del tempo per arrivarci |
| Ring modulator | Frequenza 20..4000 Hz, Tono, Velocità LFO, Profondità LFO, Mix |
| Raddoppio | Scordatura 0..25 ct, Ritardo 5..100 ms, Feedback, Stereo, Mix. Voce sinistra in su, destra in giù |
| Auto pan | Velocità, Sincro, Forma, Ampiezza. Potenza costante; identico bit per bit ad ampiezza 0 |
| Ensemble | Velocità, Profondità, Voci 3 / 6, Tono, Mix |
| Slicer | Schema 1..8 (16 passi), Velocità, Profondità, Durata, Morbidezza |
| Allarga stereo | Ampiezza (50 % = invariato), Apertura, Taglio bassi. La somma mono non cambia mai |
| **Tempo** | |
| Multi delay | Tempo (ultima ripetizione), Sincro, Ripetizioni 2 / 3 / 4 / 6, Schema Regolare / Puntato / Crescente, Feedback, Mix, Carattere (come nel Delay, su ogni ripetizione e su ciò che torna nel loop), Ping-pong (le ripetizioni alternano sinistra e destra, ogni giro scambia i lati); TAP |
| Delay con pitch | Tempo, Sincro, Semitoni +-12, Feedback, Tono, Mix; TAP |
| Delay multibanda | Largo due posti. Bande divise a 200 Hz e 2 kHz; per banda Tempo 20..2000 ms [375 / 250 / 125], Feedback [30 %], Livello -24 (muto)..+12 dB; Mix [35 %]; per banda Sincro No / 1/2 .. 1/16 (al massimo 2 s); Carattere; Ping-pong (la banda media parte a destra). Guadagno del loop al massimo 0,95, limitazione morbida e blocco DC in ogni loop; con mix a 0 il segnale è identico |
| Shimmer | Decadimento, Shimmer, Intonazione +5a / +ott. / +2 ott., Tono, Mix |
| Stutter | Durata 1/4..1/32, Ogni 1 battuta / 1/2 / 1/4, Decadimento, Direzione, Mix |

## DSP

- I pedali ritmici (Filtro a passi, Slicer, Stutter) condividono `StepClock`: agganciato alla posizione dell'host in riproduzione, altrimenti al tempo dell'host (120 se manca).
- Pedali di intonazione: Pitch shifter, Armonizzatore e Delay con pitch usano `PitchShifter` di `ofx_dsp` (granulare); la voce trasposta è in ritardo di circa 23 ms ed entra 70 ms dopo un reset, il segnale diretto non è mai ritardato e la latenza dichiarata resta 0. Le note sono seguite da 40 Hz (Mi basso del basso). Raddoppio, Shimmer e la cassa a 12 corde usano `GrainShifter` (due testine, senza allineamento delle giunzioni: le righe in uscita cadono entro poche decine di hertz dall'intonazione esatta).
- Le onde del Synth chitarra sono limitate in banda (e lavorano a frequenza doppia sotto gli 80 kHz); una nota parte quando due analisi di intonazione concordano, tipicamente 25 ms dopo la pennata (45..60 ms sulle corde basse di un basso); Armonizzatore, Feedbacker, Synth in Mono e il divisore dell'Octaver prendono l'intonazione dallo stesso inseguitore di note. L'ottava alta dell'Octaver è un banco di 81 filtri passa-banda che raddoppia la fase di ogni banda, così gli accordi restano riconoscibili.
- EQ grafici: le frequenze predefinite sono a ottave per il solito gruppo per chitarra (7 bande, 100 Hz .. 6,4 kHz) e seguono quello per basso (50 Hz .. 10 kHz) per EQ basso. Il Q di una campana segue la distanza dalle vicine. Con gruppi irregolari o molto fitti la somma di guadagni uguali ondula (circa 2..3 dB con 8..10 bande per chitarra, di più per EQ basso). Cambiando il numero di bande la curva resta e le frequenze tornano ad Auto.
- Synth chitarra in Poli: le note vengono da `PolyPitchDetector` di `ofx_dsp` (ascolto in anticipo di 30 ms per chitarra, 40 ms per basso), ogni voce ha i propri oscillatori, filtro e inviluppo; il segnale diretto non è ritardato. In Mono il rilevatore polifonico non gira. Ingresso sceglie l'estensione del rilevatore Mono (Chitarra da 70 Hz, Basso da 40 Hz).
- Tra i pedali aggiunti solo Fuzz a transistor, Overdrive a valvola, Treble booster, Drive trasparente, Drive grezzo, Distors. grezzo, Fuzz sustain, High gain, Drive per basso, Fuzz ottavato, Preamp e Nastro sono sovracampionati 4x e dichiarano una latenza.
- I pedali sono piccole classi (`src/Pedal.h`). Overdrive, distorsore e fuzz lavorano con sovracampionamento 4x. L'overdrive è un clipper morbido dopo un passa-alto a 720 Hz, in parallelo al segnale pulito, seguito da un passa-basso a 24 dB/ottava; il distorsore è un clipper duro con un contorno sui medi; il fuzz sono due stadi asimmetrici con un gate leggero.
- Ogni posto è gestito da `PedalSlot`: un tipo nuovo viene costruito su un thread di servizio e inserito senza lock (subito durante il rendering offline), con una dissolvenza di 10 ms in uscita e in entrata passando per il silenzio. Lo spegnimento dissolve in 10 ms verso il segnale diretto ritardato della latenza del pedale; un pedale spento non viene elaborato e alla riaccensione riparte da zero (20 ms di preparazione).
- Ampli e pedale NAM: guadagno, modello (`NamSlot` di `ofx_rig`), passa-alto a 5 Hz contro la componente continua, controllo toni a tre bande, livello. Ogni posto ha il proprio file.
- Cassa: i `.nam` vanno a un modello, `wav aif aiff flac ogg` alla risposta all'impulso (`IrSlot`).

## Latenza

È la somma dei pedali di saturazione (sovracampionamento), dei modelli che lavorano a una frequenza diversa da quella dell'host (ricampionamento) e del modello di cassa. Non dipende da alcun interruttore. Si aggiorna durante il funzionamento quando cambia un tipo o un file (controllata 10 volte al secondo e a file caricato).

## Editor

1120x720 per una nuova istanza; la finestra si ridimensiona liberamente (da 840x540 a 4160x1440). La scala è la minore tra larghezza / 1120 e altezza / 720; la larghezza in più allarga le due sezioni dei pedali e l'ampli, fino a 2080 (tutti i 16 posti in vista senza scorrere), e oltre resta margine. La finestra non si ridimensiona mai da sola; la sua misura è salvata con la sessione (non è un parametro e non fa parte dei preset). Tre righe: prima dell'ampli, ampli, mandata / ritorno con la cassa. Il riquadro "+" apre il menu per categorie. Clic destro su un pedale: sposta a sinistra o a destra, sposta nell'altra sezione, sostituisci, rimuovi. I pedali si possono trascinare tra posti e sezioni. Una riga con più posti di quanti ne entrano scorre, e segue il pedale trascinato. POSTI accanto a ogni riga sceglie da 8 a 16. L'ampli ha un interruttore EQ (spento di default, con le manopole attenuate). Il riquadro del Synth chitarra è largo due posti, come quello del Rotante: sopra le cinque manopole del motore, sotto Drive, Bilanciamento, Distanza e Mix, poi la velocità con le sue frecce. Il riquadro del Delay è largo due posti: sopra Tempo, Feedback, Tono e Mix; a sinistra Modo, Carattere e Inverso, a destra il gruppo Modulazione; a sinistra del footswitch il menu delle suddivisioni e Sincro, a destra TAP. Anche il riquadro del Delay multibanda è largo due posti. Ogni menu resta dentro la finestra. Treble booster, Fuzz a transistor e Overdrive a valvola hanno a sinistra del footswitch un pulsante per il transistor o la valvola. Gli EQ grafici mostrano i cursori con le frequenze sotto; una frequenza si cambia trascinando, con la rotella o scrivendola, e torna ad Auto con un doppio clic.

## Preset

Default (vuoto), Blues Drive, Ambient Clean, Funk. Senza file.

## Test

`tests/`, eseguiti a 44,1 e 96 kHz: catena vuota bit per bit, leggi delle manopole, file (mancanti, non validi, di tipo sbagliato, salvataggio e ripristino dello stato), inserimento / rimozione / spostamento, latenza verificata con un impulso e bypass, latenza aggiornata durante il funzionamento, cambi di tipo durante l'elaborazione, fuzz, stato, mono, reset, dimensioni dei blocchi, traduzioni, testi dei parametri, preset, editor, CPU di una catena completa e misure di ogni famiglia di pedali (guadagno e armoniche delle saturazioni, gate, rapporto del compressore, bande dell'equalizzatore, picco del wah, tempi del delay, escursione di vibrato e chorus, notch del phaser, velocità del tremolo, accordatore, octaver (una verifica fisica per ogni pedale aggiunto in `tests/pedal_new_tests.cpp`; `eq_tests.cpp`, `character_tests.cpp` e `poly_tests.cpp` per gli EQ grafici, i tipi di transistor e valvola e il modo Poli, con il volume a impostazioni predefinite e la CPU di ogni pedale)). I modelli di prova sono scritti dai test stessi.

## Limiti noti

- Spostando un pedale NAM il suo file viene ricaricato nel nuovo posto: per un attimo quel posto lascia passare il segnale invariato.
- Il cambio di tipo di un pedale passa per un breve silenzio.
- Le code di delay e riverbero si interrompono quando il pedale viene spento.

I testi dell'interfaccia sono in inglese e italiano. Licenza: GPLv3, codice originale basato su tecniche pubbliche.

</details>
