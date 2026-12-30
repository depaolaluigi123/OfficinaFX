<details open>
<summary><b>EN English</b></summary>

# Officina Hum Reducer (`Odhm`)

Mains hum and buzz removal. VST3 category Fx|Restoration, stereo, zero latency. GPLv3, original code from public techniques.

**Signal path.** `inGain`, optional `testTone` (a -30 dB sine at `frequency`, added before the filters so its removal shows the calibration), optional high-pass (`hpfOn`, `hpfFrequency` 20-120 Hz, 12/24/48 dB per octave as Butterworth sections), then the hum filter, then `outGain`. `listen` outputs what was removed (signal before the filters minus signal after them).

**Hum filter.** Harmonics 1 to `harmonics` (1-16) of `frequency` (40-70 Hz, 0.01 Hz steps); `includeEven` off keeps odd harmonics only. The depth of harmonics 1-8 is set individually (`notchGain1`-`8`, 0 to -60 dB, default -50 dB); harmonics 9-16 follow the depth of harmonic 8 plus `slope` dB per harmonic. All notches have the same bandwidth in hertz, `frequency / q` (default q 10: 5 Hz at 50 Hz), so a tone between two harmonics is left alone. `filterType` Notch comb: one biquad per harmonic with finite depth (numerator damping scaled by the depth, -3 dB width unchanged). `filterType` Adaptive: a least-mean-squares canceller with a cosine/sine reference per harmonic (step 2 pi bw / fs) subtracts the estimated sinusoids, scaled to the same depth.

**Auto frequency.** When `autoFrequency` is on, a background tracker scores candidates from 45 to 65 Hz (0.1 Hz grid, parabolic refinement) on harmonics 1-3 of a decimated 1 s window of the mono sum, a few candidate/harmonic pairs per decimated sample (bounded cost). The estimate is accepted only if its peak exceeds the mean score by a ratio that falls as `sensitivity` rises (4 to 24); the used frequency glides towards it with a 0.3 s time constant.

Parameter ids are in `src/HumReducerIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; 16 harmonics of 50 Hz (to 800 Hz, the parameter limit) and of 60 Hz (to 960 Hz) removed by at least 40 dB with the comb, 50 Hz also with the adaptive filter; a 440 Hz tone changes by at most 0.5 dB with both filters (theory: 0.3 dB); programme-like material with partials of 233 Hz keeps its level within 0.3 dB at defaults (theory: 0.1 dB); a 24 dB/oct high-pass at 100 Hz attenuates 30 Hz by at least 40 dB (theory 41.8 dB) and 1 kHz by less than 0.1 dB; listen plus output equals the input; auto tracking of a 52 Hz hum (4 harmonics) removes at least 20 dB; latency is zero.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Hum Reducer (`Odhm`)

Rimozione di ronzio e brusio di rete. Categoria VST3 Fx|Restoration, stereo, latenza zero. GPLv3, codice originale da tecniche pubbliche.

**Percorso del segnale.** `inGain`, `testTone` opzionale (una sinusoide a -30 dB alla `frequency`, aggiunta prima dei filtri così la sua rimozione mostra la taratura), passa-alto opzionale (`hpfOn`, `hpfFrequency` 20-120 Hz, 12/24/48 dB per ottava con sezioni Butterworth), poi il filtro del ronzio, poi `outGain`. `listen` dà in uscita ciò che è stato rimosso (segnale prima dei filtri meno segnale dopo).

**Filtro del ronzio.** Armoniche da 1 a `harmonics` (1-16) di `frequency` (40-70 Hz, passi di 0,01 Hz); con `includeEven` spento restano solo le armoniche dispari. La profondità delle armoniche 1-8 è impostata singolarmente (`notchGain1`-`8`, da 0 a -60 dB, predefinito -50 dB); le armoniche 9-16 seguono la profondità dell'armonica 8 più `slope` dB per armonica. Tutti i notch hanno la stessa larghezza in hertz, `frequency / q` (q predefinito 10: 5 Hz a 50 Hz), così un tono tra due armoniche non viene toccato. `filterType` Notch comb: un biquad per armonica con profondità finita (smorzamento del numeratore scalato dalla profondità, larghezza a -3 dB invariata). `filterType` Adaptive: un cancellatore a minimi quadrati medi con riferimento coseno/seno per armonica (passo 2 pi bw / fs) sottrae le sinusoidi stimate, scalate alla stessa profondità.

**Frequenza automatica.** Con `autoFrequency` acceso, un tracker in background valuta i candidati da 45 a 65 Hz (griglia di 0,1 Hz, raffinamento parabolico) sulle armoniche 1-3 di una finestra decimata di 1 s della somma mono, con poche coppie candidato/armonica per campione decimato (costo limitato). La stima è accettata solo se il suo picco supera il punteggio medio di un rapporto che scende al crescere di `sensitivity` (da 4 a 24); la frequenza usata scivola verso di essa con costante di tempo di 0,3 s.

Gli id dei parametri sono in `src/HumReducerIds.h`; tutti i plugin hanno anche `mono` e `bypass` dell'host.

**Test** (`tests/`, 44,1 e 96 kHz): controlli condivisi; 16 armoniche di 50 Hz (fino a 800 Hz, limite del parametro) e di 60 Hz (fino a 960 Hz) rimosse di almeno 40 dB con il pettine, 50 Hz anche con il filtro adattivo; un tono di 440 Hz cambia al massimo di 0,5 dB con entrambi i filtri (teoria: 0,3 dB); materiale tipo programma con parziali di 233 Hz mantiene il livello entro 0,3 dB ai valori predefiniti (teoria: 0,1 dB); un passa-alto da 24 dB/ott a 100 Hz attenua 30 Hz di almeno 40 dB (teoria 41,8 dB) e 1 kHz meno di 0,1 dB; listen più uscita uguale all'ingresso; il tracking automatico di un ronzio a 52 Hz (4 armoniche) rimuove almeno 20 dB; latenza zero.

</details>
