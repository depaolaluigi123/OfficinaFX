<details open>
<summary><b>EN English</b></summary>

# Officina Bass Harmonics (`Obas`)

Bass enhancer: psychoacoustic harmonics and subharmonic synthesis, so low notes stay audible on small speakers. VST3 category Fx|Other, stereo, no latency, no oversampling needed (all processing is band-limited below about 1.5 kHz).

**Signal flow** (per channel). The band below `frequency` (20-250 Hz) is split with a Linkwitz-Riley 4th-order crossover: `direct` is the high output, `origBass` scales the low output, and an allpass residual (input - low - high) is added at min(direct, origBass) so that unity gains give an exact null. An optional 2nd-order high-pass (`highpass`: Off, 20...60 Hz) cleans the band that feeds the generators and the `origBass` path.
Output = `direct` x high + `origBass` x low + `harmonics` x H + `subAmount` x S, then `outGain`. With all generator amounts at 0, `origBass` 0 dB and `direct` 0 dB the plugin is an exact null.

- **Harmonics**: the band is normalised by a tracked envelope (`response`: Tight 15 ms, Loose 60 ms), then Chebyshev polynomials T2...T5 produce the 2nd-5th harmonics at a level that does not depend on the input level. `harmonicsDecay` sets the ratio r between successive harmonics (r = 0.95 - 0.9 x decay; weights 1, r, r^2, r^3, normalised). The result is DC-blocked and low-passed at 6 x `frequency`.
- **Subharmonic**: an octave divider (flip-flop toggled at the falling zero crossings of the band low-passed at 2 x `subRange`, with hysteresis) gives a square wave at half the frequency; it is smoothed by a 4th-order low-pass at `subRange` (25-80 Hz), scaled by the envelope, and delayed by `subAlign` (0-10 ms).
- `origBass` (-inf...0 dB) and `direct` (-inf...+6 dB) scale the original band and the rest. `monitor` (Off / Harmonics only / Sub only) solos a generator. `mode` chooses Harmonics, Subharmonic or Both.

Parameter ids are in `src/BassHarmonicsIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz: shared checks plus null with zero amounts, 120/180 Hz energy of a 60 Hz sine (>= -30 dB), 40 Hz of an 80 Hz sine (>= -20 dB), original bass removal, monitor routing. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Bass Harmonics (`Obas`)

Potenziatore di bassi: armoniche psicoacustiche e sintesi subarmonica, per far sentire le note gravi anche su piccoli altoparlanti. Categoria VST3 Fx|Other, stereo, nessuna latenza, nessun oversampling necessario (tutto è limitato in banda sotto circa 1,5 kHz).

**Flusso del segnale** (per canale). La banda sotto `frequency` (20-250 Hz) viene separata con un crossover Linkwitz-Riley del 4° ordine: `direct` è l'uscita alta, `origBass` scala l'uscita bassa e un residuo passa-tutto (ingresso - basso - alto) è sommato a min(direct, origBass) così che guadagni unitari diano un null esatto. Un passa-alto opzionale del 2° ordine (`highpass`: Off, 20...60 Hz) pulisce la banda che alimenta i generatori e il percorso `origBass`.
Uscita = `direct` x alto + `origBass` x basso + `harmonics` x H + `subAmount` x S, poi `outGain`. Con quantità dei generatori a 0, `origBass` a 0 dB e `direct` a 0 dB il plugin è un null esatto.

- **Armoniche**: la banda è normalizzata da un inviluppo (`response`: Tight 15 ms, Loose 60 ms); i polinomi di Chebyshev T2...T5 producono le armoniche 2a-5a con livello indipendente dal livello d'ingresso. `harmonicsDecay` imposta il rapporto r tra armoniche successive (r = 0,95 - 0,9 x decay; pesi 1, r, r^2, r^3, normalizzati). Il risultato è privato della continua e filtrato passa-basso a 6 x `frequency`.
- **Subarmonica**: un divisore d'ottava (flip-flop commutato ai passaggi per zero in discesa della banda filtrata a 2 x `subRange`, con isteresi) produce un'onda quadra a metà frequenza; è addolcita da un passa-basso del 4° ordine a `subRange` (25-80 Hz), scalata dall'inviluppo e ritardata di `subAlign` (0-10 ms).
- `origBass` (-inf...0 dB) e `direct` (-inf...+6 dB) scalano la banda originale e il resto. `monitor` (Off / Harmonics only / Sub only) isola un generatore. `mode` sceglie Armoniche, Subarmonica o Entrambe.

Gli id dei parametri sono in `src/BassHarmonicsIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz: controlli condivisi più null con quantità zero, energia a 120/180 Hz di un seno a 60 Hz (>= -30 dB), 40 Hz di un seno a 80 Hz (>= -20 dB), rimozione del basso originale, instradamento del monitor. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
