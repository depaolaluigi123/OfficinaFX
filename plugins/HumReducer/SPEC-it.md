[English](SPEC.md) | **Italiano**

# Officina Hum Reducer (`Odhm`)

Rimozione di ronzio e brusio di rete. Categoria VST3 Fx|Restoration, stereo, latenza zero. GPLv3, codice originale da tecniche pubbliche.

**Percorso del segnale.** `inGain`, `testTone` opzionale (una sinusoide a -30 dB alla `frequency`, aggiunta prima dei filtri così la sua rimozione mostra la taratura), passa-alto opzionale (`hpfOn`, `hpfFrequency` 20-120 Hz, 12/24/48 dB per ottava con sezioni Butterworth), poi il filtro del ronzio, poi `outGain`. `listen` dà in uscita ciò che è stato rimosso (segnale prima dei filtri meno segnale dopo).

**Filtro del ronzio.** Armoniche da 1 a `harmonics` (1-16) di `frequency` (40-70 Hz, passi di 0,01 Hz); con `includeEven` spento restano solo le armoniche dispari. La profondità delle armoniche 1-8 è impostata singolarmente (`notchGain1`-`8`, da 0 a -60 dB, predefinito -50 dB); le armoniche 9-16 seguono la profondità dell'armonica 8 più `slope` dB per armonica. Tutti i notch hanno la stessa larghezza in hertz, `frequency / q` (q predefinito 10: 5 Hz a 50 Hz), così un tono tra due armoniche non viene toccato. `filterType` Notch comb: un biquad per armonica con profondità finita (smorzamento del numeratore scalato dalla profondità, larghezza a -3 dB invariata). `filterType` Adaptive: un cancellatore a minimi quadrati medi con riferimento coseno/seno per armonica (passo 2 pi bw / fs) sottrae le sinusoidi stimate, scalate alla stessa profondità.

**Frequenza automatica.** Con `autoFrequency` acceso, un tracker in background valuta i candidati da 45 a 65 Hz (griglia di 0,1 Hz, raffinamento parabolico) sulle armoniche 1-3 di una finestra decimata di 1 s della somma mono, con poche coppie candidato/armonica per campione decimato (costo limitato). La stima è accettata solo se il suo picco supera il punteggio medio di un rapporto che scende al crescere di `sensitivity` (da 4 a 24); la frequenza usata scivola verso di essa con costante di tempo di 0,3 s.

Gli id dei parametri sono in `src/HumReducerIds.h`; tutti i plugin hanno anche `mono` e `bypass` dell'host.

**Test** (`tests/`, 44,1 e 96 kHz): controlli condivisi; 16 armoniche di 50 Hz (fino a 800 Hz, limite del parametro) e di 60 Hz (fino a 960 Hz) rimosse di almeno 40 dB con il pettine, 50 Hz anche con il filtro adattivo; un tono di 440 Hz cambia al massimo di 0,5 dB con entrambi i filtri (teoria: 0,3 dB); materiale tipo programma con parziali di 233 Hz mantiene il livello entro 0,3 dB ai valori predefiniti (teoria: 0,1 dB); un passa-alto da 24 dB/ott a 100 Hz attenua 30 Hz di almeno 40 dB (teoria 41,8 dB) e 1 kHz meno di 0,1 dB; listen più uscita uguale all'ingresso; il tracking automatico di un ronzio a 52 Hz (4 armoniche) rimuove almeno 20 dB; latenza zero.
