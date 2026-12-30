<details open>
<summary><b>EN English</b></summary>

# Officina Parametric EQ

Flagship parametric equaliser of the OfficinaFX suite. VST3, plugin code `Opeq`, category Fx | EQ. Stereo, with the suite-wide `mono` switch and host bypass.

## Features

- 24 bands. Types: Bell, Low shelf, High shelf, Low cut, High cut, Notch, Band-pass, Tilt shelf, All pass.
- Cut slopes 6, 12, 18, 24, 30, 36, 48, 72, 96 dB/oct (Butterworth cascades; the Q knob adds resonance on the most resonant section). Shelves: slope 6 dB/oct is first order, anything else is second order.
- Per-band placement: Stereo, Left, Right, Mid, Side.
- Dynamic bands (Bell, Low shelf, High shelf): threshold, range, attack, release.
- Three phase modes: Zero latency (bilinear designs), Natural (analogue-matched designs, still zero latency), Linear (symmetric FIR through partitioned convolution, quality Low/Medium/High/Max).
- Analyzer (Off, Pre, Post, Pre+Post; speed; range), A/B slots with copy, auto gain, gain scale (-200..+200 %), input/output gain, output pan, polarity invert L/R, character (Clean, Subtle, Warm).
- English / Italian interface, 8 factory presets.

## Parameters

Global: `phaseMode`, `linearQuality`, `inGain`, `outGain`, `autoGain`, `gainScale`, `analyzer`, `analyzerSpeed`, `analyzerRange`, `abState`, `character`, `outPan`, `phaseInvL`, `phaseInvR`, plus `mono` and `bypass`.

Per band k = 1..24: `on<k>`, `type<k>`, `freq<k>`, `gain<k>`, `q<k>`, `slope<k>`, `place<k>`, `dyn<k>`, `dynThr<k>`, `dynRange<k>`, `dynAttack<k>`, `dynRelease<k>`.

## Implementation notes

- Every band is derived from an analogue prototype. Zero latency uses the prewarped bilinear transform. Natural uses the shared analogue-matched biquad design (`ofx/dsp/EqKit.h`) for bells and second-order shelves; cuts use matched poles. Against the analogue curve the 18 kHz bell at 44.1 kHz stays within 0.5 dB up to 0.9 x Nyquist (tests).
- IIR engine: 32-sample chunks, double precision, transposed direct form II, 12 ms smoothing of frequency, Q and gain. Mid/Side bands run in the M/S domain, Left/Right bands in L/R.
- Linear mode: four partitioned convolvers (L, R, Mid, Side) with kernels designed on a worker thread from the matched magnitudes (Blackman-Harris window) and swapped lock-free with a cross-fade. Taps 2047 / 8191 / 16383 / 32767 (scaled with the sample rate); latency = partition size + (taps - 1) / 2, reported to the host. Dynamic bands are static in Linear mode (the GUI says so).
- Mode and quality changes use a 4 ms fade out / fade in.
- Mono switch: only the mono sum is processed; Left, Right and Side bands are skipped and the output is identical on both channels.
- Auto gain compensates the average response (64 log-spaced points, 20 Hz - 20 kHz, power average), limited to +-24 dB.
- Output is bounded by a soft limiter above +-16.

## Deviations from the design note

- Character uses an anti-derivative anti-aliased tanh saturator instead of 2x oversampling.
- The linear-phase "FFT size" of the note is realised as kernel length (taps) with a separate partition latency.

## Tests

Shared checks (fuzz, state round trip, mono, bypass, latency, translations, parameter text, presets, editor) at 44.1 and 96 kHz, plus: bell against the cookbook response (+-0.1 dB), matched design against the analogue prototype, linear-phase impulse symmetry and latency, flat linear = pure delay, all cut slopes one octave beyond cutoff (+-1.5 dB, both low and high cut, Zero latency and Natural), Side band leaves a mono input unchanged, auto gain keeps pink-noise RMS within 1 dB, dynamic band, A/B, gain scale, output stage, character.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Parametric EQ

Equalizzatore parametrico di punta della suite OfficinaFX. VST3, codice plugin `Opeq`, categoria Fx | EQ. Stereo, con l'interruttore `mono` comune a tutta la suite e il bypass dell'host.

## Caratteristiche

- 24 bande. Tipi: Campana, Shelf basso, Shelf alto, Taglio basso, Taglio alto, Notch, Passa-banda, Shelf inclinato, Passa-tutto.
- Pendenze dei tagli 6, 12, 18, 24, 30, 36, 48, 72, 96 dB/ott (cascate Butterworth; il Q aggiunge risonanza alla sezione piu' risonante). Shelf: la pendenza 6 dB/ott e' del primo ordine, le altre del secondo.
- Posizione per banda: Stereo, Sinistra, Destra, Centro (Mid), Laterale (Side).
- Bande dinamiche (Campana, Shelf basso, Shelf alto): soglia, gamma, attacco, rilascio.
- Tre modi di fase: Zero latenza (progetti bilineari), Naturale (progetti adattati all'analogico, sempre a latenza zero), Lineare (FIR simmetrico con convoluzione a partizioni, qualita' Bassa/Media/Alta/Massima).
- Analizzatore (Off, Pre, Post, Pre+Post; velocita'; gamma), memorie A/B con copia, auto gain, scala del guadagno (-200..+200 %), guadagno di ingresso/uscita, pan di uscita, inversione di polarita' S/D, carattere (Pulito, Sottile, Caldo).
- Interfaccia inglese / italiano, 8 preset di fabbrica.

## Parametri

Globali: `phaseMode`, `linearQuality`, `inGain`, `outGain`, `autoGain`, `gainScale`, `analyzer`, `analyzerSpeed`, `analyzerRange`, `abState`, `character`, `outPan`, `phaseInvL`, `phaseInvR`, piu' `mono` e `bypass`.

Per banda k = 1..24: `on<k>`, `type<k>`, `freq<k>`, `gain<k>`, `q<k>`, `slope<k>`, `place<k>`, `dyn<k>`, `dynThr<k>`, `dynRange<k>`, `dynAttack<k>`, `dynRelease<k>`.

## Note di implementazione

- Ogni banda deriva da un prototipo analogico. Zero latenza usa la trasformata bilineare con prewarping. Naturale usa per campane e shelf del secondo ordine il progetto biquad condiviso adattato al prototipo analogico (`ofx/dsp/EqKit.h`); i tagli usano poli adattati. Rispetto alla curva analogica la campana a 18 kHz e 44,1 kHz resta entro 0,5 dB fino a 0,9 x Nyquist (test).
- Motore IIR: blocchi da 32 campioni, doppia precisione, forma diretta II trasposta, smorzamento di 12 ms di frequenza, Q e guadagno. Le bande Mid/Side lavorano nel dominio M/S, quelle Sinistra/Destra nel dominio L/R.
- Modo Lineare: quattro convolutori a partizioni (S, D, Mid, Side) con kernel calcolati in un thread di lavoro dai moduli adattati (finestra Blackman-Harris) e scambiati senza lock con dissolvenza incrociata. Tap 2047 / 8191 / 16383 / 32767 (scalati con la frequenza di campionamento); latenza = dimensione partizione + (tap - 1) / 2, comunicata all'host. Le bande dinamiche in modo Lineare sono statiche (lo dice l'interfaccia).
- I cambi di modo e di qualita' usano una dissolvenza di 4 ms in uscita e in ingresso.
- Interruttore mono: si elabora solo la somma mono; le bande Sinistra, Destra e Side sono saltate e l'uscita e' identica sui due canali.
- L'auto gain compensa la risposta media (64 punti logaritmici, 20 Hz - 20 kHz, media di potenza), limitata a +-24 dB.
- L'uscita e' limitata da un limitatore morbido oltre +-16.

## Differenze rispetto alla nota di progetto

- Il carattere usa un saturatore tanh con anti-aliasing per primitiva invece del sovracampionamento 2x.
- La "dimensione FFT" della nota per la fase lineare e' realizzata come lunghezza del kernel (tap), con latenza di partizione separata.

## Test

Controlli condivisi (fuzz, andata e ritorno dello stato, mono, bypass, latenza, traduzioni, testo dei parametri, preset, editor) a 44,1 e 96 kHz, piu': campana contro la risposta di riferimento (+-0,1 dB), progetto adattato contro il prototipo analogico, simmetria e latenza della risposta all'impulso in fase lineare, lineare piatto = ritardo puro, tutte le pendenze di taglio un'ottava oltre la frequenza di taglio (+-1,5 dB, taglio basso e alto, Zero latenza e Naturale), banda Side lascia invariato un ingresso mono, l'auto gain mantiene l'RMS del rumore rosa entro 1 dB, banda dinamica, A/B, scala del guadagno, stadio di uscita, carattere.

</details>
