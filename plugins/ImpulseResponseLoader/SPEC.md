<details open>
<summary><b>EN English</b></summary>

# Officina Impulse Response Loader - specification

Zero-latency convolution reverb (stereo, host bypass, `mono` switch). Two impulse-response slots (A / B) mixed with a crossfade. No third-party impulse responses are shipped: the built-in sources are generated in code.

## Engine
- Non-uniform partitioned convolution (own FFT code): direct form for taps 0..127, then three uniform-partition tiers (64, 512, 4096 samples) with the work spread over each block. Latency: 0 samples.
- Engines are built on a background thread and swapped atomically; the audio thread never allocates, locks or reads files. Swaps crossfade over 30 ms (the first set is applied immediately). Impulse responses are limited to 524288 samples (longer ones are cut with a fade-out).
- Sources per slot: None, File (wav, aiff, flac, ogg; 1, 2 or 4 channels), Small room, Large hall, Plate (stereo), Cabinet 1x12 / 4x12 / 2x10 (mono; filtered noise, resonances and reflections). Missing or unreadable files are reported in the editor and processed as silence.
- File paths are stored in the session state (properties `slotAPath`, `slotBPath`).

## Parameters
`sourceA`, `sourceB`, `crossfadeAB` (0..100 %), `irFormat` (Auto, Mono, Stereo, True stereo), `inGain`, `preDelay` (0..500 ms), `irStart` (0..1000 ms), `irLength` (1..100 %, 15 % fade-out), `stretch` (50..200 %, resampling), `reverse`, `normalize`, `phaseInvL/R`, 3-band EQ (`lowFreq/Gain/Q` shelf, `midFreq/Gain/Q` bell, `highFreq/Gain/Q` shelf), `delayL/R` (0..20 ms), `lowCut`, `highCut`, `dryGain`, `wetGain`, `mix`, `outGain`.
Differences from the design notes: slots are chosen with `sourceA` / `sourceB` (choice, includes "File") instead of `slotA` / `slotB`; `irLength` starts at 1 %, not 0 %.
The output passes a transparent safety limiter (linear up to +24 dBFS, asymptote +30 dBFS) so extreme gain settings stay bounded.

## Tests (44.1 and 96 kHz)
Identity IR null (< -120 dB); exact 2-tap echo (delays 50..90000, error < 1e-5); equals direct convolution (< -110 dB, several block patterns); loading never blocks (worst block < 25 ms while a 1.5 s build runs); A/B 50 % equals the average (< -100 dB); generated IRs; stretch/length; file round trip and missing file; delay/phase; plus the shared checks (fuzz, state, mono, bypass, latency, translations, parameter text, presets, editor).

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Impulse Response Loader - specifica

Riverbero a convoluzione a latenza zero (stereo, bypass dell'host, interruttore `mono`). Due slot di risposta all'impulso (A / B) uniti da un crossfade. Non sono incluse risposte di terze parti: le sorgenti integrate sono generate nel codice.

## Motore
- Convoluzione partizionata non uniforme (FFT propria): forma diretta per i campioni 0..127, poi tre livelli di partizioni uniformi (64, 512, 4096) con il lavoro distribuito su ogni blocco. Latenza: 0 campioni.
- I motori sono costruiti in un thread di sfondo e sostituiti in modo atomico; il thread audio non alloca, non usa lock e non legge file. Il cambio fa un crossfade di 30 ms (il primo set e' applicato subito). Le risposte sono limitate a 524288 campioni (le piu' lunghe sono tagliate con dissolvenza).
- Sorgenti per slot: Nessuna, File (wav, aiff, flac, ogg; 1, 2 o 4 canali), Stanza piccola, Sala grande, Piastra (stereo), Cassa 1x12 / 4x12 / 2x10 (mono; rumore filtrato, risonanze e riflessioni). I file mancanti o illeggibili sono segnalati nell'editor e trattati come silenzio.
- I percorsi dei file sono salvati nello stato (proprieta' `slotAPath`, `slotBPath`).

## Parametri
Come nella versione inglese. Differenze dalle note di progetto: gli slot si scelgono con `sourceA` / `sourceB` (scelta che include "File") invece di `slotA` / `slotB`; `irLength` parte da 1 %, non da 0 %.
L'uscita passa da un limitatore di sicurezza trasparente (lineare fino a +24 dBFS, asintoto +30 dBFS) per mantenere limitate le impostazioni estreme.

## Test (44,1 e 96 kHz)
Impulso identita' = nullo (< -120 dB); eco esatto a 2 campioni; uguale alla convoluzione diretta (< -110 dB); il caricamento non blocca mai l'audio; A/B al 50 % = media (< -100 dB); IR generate; stretch/lunghezza; stato con file e file mancante; ritardo/fase; piu' i controlli condivisi.

</details>
