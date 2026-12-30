<details open>
<summary><b>EN English</b></summary>

# Officina Reverb - specification

Algorithmic reverb (stereo, host bypass, `mono` switch). Twelve algorithms: Room, Hall, Chamber, Plate (four voicings: bright short, neutral, warm, dark long), Ambience, Church, Spring-like, Reverse, Gated, Non-linear, Bloom (the onset swells through a rising sparse filter ahead of the tail), Vintage Digital (band limit, low sample rate and coarse converters around the tail, stronger modulation).

## Engine
- Tail: 16-line feedback delay network with Hadamard mixing, Hermite-interpolated modulated delays, in-loop allpass diffusion, three-band decay (low / mid / high ratios and crossover frequencies) derived from the RT60, input diffusers, tail density and diffusion controls.
- Early reflections: designed tap patterns per model (Off, Small room, Large room, Hall, Studio, Stage) with distance, room size, variation, absorption and low cut.
- Spring-like is a model of three dispersive loops per channel feeding the network. Reverse, Gated and Non-linear shape the tail with onset-triggered envelopes (they are envelope emulations, not true reversal).
- Pre-delay (ms or tempo sync), build-up, width, decorrelation, input filters, four-band output EQ, ducking / expanding dynamics, freeze, drive, analog noise, wet/dry, dry / wet levels, wet only.
- Real-time safe: no allocation or locking in the audio path, denormal protection, bounded output; control-rate smoothing (32 samples).

## Tests (44.1 and 96 kHz)
RT60 at 1 kHz within +-15 % of `decay` (measured +-2.5 %, octave band, T30 extrapolated); band ratios change the decay; L/R tail correlation |c| < 0.5 (measured < 0.05); width 0 is mono; freeze drops less than 1 dB/s (measured about 0.3); bounded at extremes; algorithm switching while playing; dry-only path bit-exact; wet loudness -7..+1 dB relative to input (measured -4.3..-5.6); tail smoothness (spectral roughness < 10 dB, autocorrelation peak < 0.2, normalised echo density > 0.85); pre-delay; early reflection pattern; reverse / gated / non-linear envelopes; build-up; ducking; expander; output EQ; input filters; plate voicings and damper; every preset; plus the shared checks.
The tolerances marked "mine" in the test source (roughness, autocorrelation, echo density, wet loudness window) were defined by the author, not given by the design notes.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Reverb - specifica

Riverbero algoritmico (stereo, bypass dell'host, interruttore `mono`). Dodici algoritmi: Room, Hall, Chamber, Plate (quattro voci: brillante corta, neutra, calda, scura lunga), Ambience, Church, Spring-like, Reverse, Gated, Non-linear, Bloom (in italiano Fioritura: l'attacco cresce attraverso un filtro sparso crescente prima della coda), Vintage Digital (Digitale vintage: banda limitata, campionamento basso e convertitori grezzi attorno alla coda, modulazione più marcata).

## Motore
- Coda: rete di 16 linee di ritardo con matrice di Hadamard, ritardi modulati con interpolazione di Hermite, diffusione con all-pass nel loop, decadimento a tre bande (rapporti basso / medio / alto e frequenze di incrocio) ricavato dall'RT60, diffusori d'ingresso, controlli di densita' e diffusione.
- Prime riflessioni: schemi di tap progettati per modello (Off, Stanza piccola, Stanza grande, Sala, Studio, Palco) con distanza, dimensione, variazione, assorbimento e taglio dei bassi.
- Spring-like e' un modello di tre anelli dispersivi per canale che alimentano la rete. Reverse, Gated e Non-linear modellano la coda con inviluppi attivati dall'attacco (sono emulazioni a inviluppo, non vere inversioni).
- Pre-delay (ms o sync al tempo), crescita, ampiezza, decorrelazione, filtri d'ingresso, EQ di uscita a quattro bande, dinamica ducking / espansione, freeze, drive, rumore analogico, wet/dry, livelli dry / wet, solo wet.
- Sicuro per il tempo reale: nessuna allocazione o lock nel percorso audio, protezione dai denormali, uscita limitata; smoothing a frequenza di controllo (32 campioni).

## Test (44,1 e 96 kHz)
RT60 a 1 kHz entro +-15 % di `decay` (misurato +-2,5 %); i rapporti di banda cambiano il decadimento; correlazione L/R della coda |c| < 0,5 (misurata < 0,05); ampiezza 0 = mono; freeze con calo < 1 dB/s (misurato circa 0,3); uscita limitata agli estremi; cambio di algoritmo in riproduzione; percorso solo dry identico al bit; loudness del wet -7..+1 dB (misurata -4,3..-5,6); uniformita' della coda; pre-delay; schema delle prime riflessioni; inviluppi reverse / gated / non-linear; crescita; ducking; espansore; EQ di uscita; filtri d'ingresso; voci della piastra e smorzatore; tutti i preset; piu' i controlli condivisi.
Le soglie "mie" nei test (rugosita' spettrale, autocorrelazione, densita' di eco, finestra di loudness) sono state definite dall'autore, non dalle note di progetto.

</details>
