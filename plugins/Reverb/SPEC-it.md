[English](SPEC.md) | **Italiano**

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
