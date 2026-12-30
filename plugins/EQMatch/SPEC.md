<details open>
<summary><b>EN English</b></summary>

# Officina EQ Match (`Oeqm`)

Moves the tonal balance of a track towards a reference. The plugin measures the average spectrum of the track (source) and of a reference (played live, from a sidechain, or read from an audio file), builds the EQ curve that turns one into the other, and applies it with a linear-phase or a minimum-phase filter. It is meant to be set once and left alone, not for fast automation.

## Parameters

Ids in `src/EQMatchIds.h`. Defaults in brackets.

- `learnSource`, `learnReference` on/off [off]. Only one can be on: switching one on switches the other off. Both are forced off when a state is loaded or a preset is recalled (presets never touch them).
- `amount` 0..150 % [100].
- `smoothing` 0..100 % [40]: Gaussian smoothing of the curve over frequency, sigma from 1/6 octave (0 %) to 2 octaves (100 %), logarithmic: `sigma = 1/6 * 12^(smoothing/100)` octaves.
- `lowFreq` 20..1000 Hz [40], `highFreq` 1..20 kHz [16 kHz] (logarithmic): the active zone of the correction.
- `maxGain` 3..24 dB [12].
- `phase` Linear / Minimum [Linear].
- `levelMatch` on/off [on]: removes the average level difference over the active zone, so that only the tone changes.
- `outGain` -24..+24 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input and output peak, L/R.
- Not parameters, but saved in the plugin state: the two curves (120 values each, in 0.01 dB steps), the time learned for each, and the name of the reference file (see below).

Buses: stereo in, stereo out, optional stereo sidechain (disabled by default).

## Learning

Both curves are the same kind of measurement: the average power spectrum in 120 logarithmic bands from 20 Hz to 20 kHz (equal ratio of 1.059 between bands).

- STFT frames of 4096 samples up to 50 kHz (8192 up to 100 kHz, 16384 above), Hann window, hop = half a frame, the two channels analysed together (power averaged over L and R; with `mono` on, the average of L and R).
- Frames whose RMS is below -60 dBFS are ignored, so silence and fade-outs do not disturb the measurement. The time learned counts only the frames that were used.
- The power of each band is the mean of the FFT bins inside it; where a band is narrower than one bin (below about 200 Hz at 44.1 kHz) the power is interpolated between the two nearest bins. Powers are accumulated and the result is their cumulative mean in dB. Bands above 97 % of the Nyquist frequency of a low-rate file keep the value of the last band that exists.
- The sums do not depend on the frame size, so learning can continue after a change of sample rate, and a curve learned at one rate works at any other.
- `learnSource` measures the input before the EQ. `learnReference` measures the sidechain when the sidechain bus is active (in LV2: once it has carried a signal, since LV2 cannot tell an unconnected sidechain from silence), otherwise the input. Switching a learn switch off and on again continues the same measurement (cumulative mean); Clear, Swap, loading a file or loading a state starts a new one.
- While learning, the curve is published about every 100 ms, so the EQ line follows the measurement.
- **Load reference file...**: a chooser (WAV, AIFF, FLAC; Ogg when the build supports it) and a background thread with `juce::AudioFormatManager`. Any sample rate; the first 10 minutes are analysed with the same analysis and replace the reference. The name of the file is shown and saved in the state until the reference is replaced. Errors (unreadable file, too quiet or too short) are shown in the editor.
- Buttons: Clear source, Clear reference, Swap.

The curves are stored in `std::atomic<float>` arrays read through a sequence counter. The audio thread never takes a lock: it writes its own measurement, and skips a publication (retrying at the next block) if another thread is writing at that moment.

## The matching curve

Per band, in this order:

1. `D = reference - source` in dB. Without both curves the curve is 0 everywhere.
2. Outside `lowFreq .. highFreq` the difference is held at the value of the zone edge (so far-away bands do not pull in the edges).
3. With `levelMatch`, the mean of `D` over the active zone is subtracted.
4. Gaussian smoothing in octaves (weights renormalised at the two ends).
5. Fade to 0 outside the zone: raised cosine over 1/3 octave below `lowFreq` and above `highFreq`.
6. Multiplied by `amount / 100`.
7. Soft limit to +-`maxGain`: linear up to 60 % of `maxGain`, then `knee + (max - knee) * tanh ((|x| - knee) / (max - knee))`. A plain tanh would already shrink +6 dB to 5.5 dB at the default 12 dB, which would spoil the matching.

## Filter

Both filters have the same number of taps: 4095 up to 50 kHz, 16383 above (the resolution in Hz stays about the same). Both are always fed with the input; the output is a 20 ms cross-fade between them, so switching `phase` never clicks.

- **Linear**: `LinearPhaseEq` (symmetric FIR designed by frequency sampling, Blackman-Harris window, partitioned convolution). Latency: partition + (taps - 1) / 2 = 3071 samples (69.6 ms at 44.1 kHz) up to 50 kHz, 10239 samples (106.7 ms at 96 kHz) above.
- **Minimum**: the same magnitude, turned into a minimum-phase kernel with the real cepstrum (FFT of at least 4 times the taps, folded cepstrum, exponential, the last 10 % of the taps faded out), run with `PartitionedConvolver`. Latency = its partition only: 512 samples (11.6 ms at 44.1 kHz) up to 50 kHz, 1024 samples (10.7 ms at 96 kHz) above.
- The reported latency follows `phase` (at once on the message thread, asynchronously when the host automates it).
- Kernels are designed by a worker thread (never on the audio thread) whenever the curves or the settings change, and handed to the audio thread through the cross-faded kernel swap of the convolvers (a kernel not yet taken over makes the next design wait for the next 12 ms tick).
- Without both curves, or when the curve is flat (amount 0), the kernel is a unit impulse and the plugin is an exact delay of the reported latency.
- `mono`: L and R both receive the average, one channel is copied to the other, so the outputs are identical.
- Output: `outGain` (20 ms smoothing), clamp +-32, non-finite values cleaned and the state reset.

## GUI

Base size 840 x 470, accent green `#8FBF7A`. Graph with the source (copper), the reference (blue) and the applied EQ curve (green), legend, -24..+24 dB scale; source and reference are drawn without their common mean level, so only their shape and relative level show. IN / OUT meters. Panel Learn: two buttons that show the time learned (a bar fills in 30 s) and blink while learning, Clear buttons, Swap, Load reference file, the file name or the error, and a one-line hint. Panel Matching curve: Amount, Smoothing, Max gain, Level match, Phase. Panel Range and level: Low freq, High freq, Output.

Presets: Default, Half Way, Gentle Broad, Detailed, Low Latency.

## Tests

Run at 44.1 and 96 kHz (`tests/eqmatch_tests.cpp`), values are printed. Generic: fuzz (with and without sidechain), mono, bypass (both phases), translations, parameter text, presets, editor (also with curves, English and Italian), state round trip (with the two learn switches kept off, see below). Specific: white noise as source and the same noise through a +6 dB high shelf at 5 kHz and a -5 dB bell at 400 Hz as reference: reconstructed curve within 1 dB from 60 Hz to 14 kHz (measured 0.07 dB over 20 s); processed source against the reference within 1 dB in both phase modes (about 0.3 dB); learned at one rate and run at another (0.3 to 0.4 dB); level match ignores a +12 dB offset (curves identical, output level equal); amount 0, no curves and only one curve are an exact delay (null below -100 dB, measured exact); state round trip of the curves (0.005 dB, the quantisation of the format); file loading from a WAV written by the test, at another rate, mono at 22.05 kHz, unreadable and silent files; sidechain as reference; learning independent of block size; latency of both modes against an impulse and against a tone; minimum phase latency smaller than linear; clean phase switch; limits (`maxGain`, zone, smoothing); results independent of block size.

## Known limits

- The frequency resolution of the correction is limited by the kernel: about 40 Hz (44.1 kHz) or 25 Hz (96 kHz) at the low end, so very narrow features below 100 Hz are smoothed. Linear phase costs 70-107 ms of latency; Minimum has 11 ms but changes the phase.
- The curves are measured on whole programme material: a short or very different passage gives a different curve. The correction is static: it is not a dynamic EQ.
- The generic state check of the test harness randomises every parameter and compares the live values with the restored ones; since a restored session never resumes learning (both switches are forced off), `state_round_trip` is a copy of that check that leaves the two learn switches out.
- The gate at -60 dBFS RMS is fixed. With `mono` on the sidechain is also summed to mono.
- Changing the curves or settings while the audio runs updates the filter within about 25-60 ms; during a big change the sound moves between two kernels with a cross-fade of one partition.
- `LinearPhaseEq.h` (shared library) produces a `-Wswitch-enum` warning on GCC; the include is wrapped in a diagnostic pragma in `EQMatchEngine.h`.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina EQ Match (`Oeqm`)

Sposta l'equilibrio tonale di una traccia verso quello di un riferimento. Il plugin misura lo spettro medio della traccia (sorgente) e di un riferimento (suonato dal vivo, dal sidechain o letto da un file audio), costruisce la curva di EQ che trasforma l'uno nell'altro e la applica con un filtro a fase lineare o a fase minima. Si imposta una volta e si lascia stare: non è pensato per automazioni veloci.

## Parametri

Id in `src/EQMatchIds.h`. Valori predefiniti tra parentesi.

- `learnSource`, `learnReference` acceso/spento [spento]. Ne può essere acceso uno solo: accendendone uno l'altro si spegne. Entrambi vengono spenti quando si carica uno stato o un preset (i preset non li toccano).
- `amount` 0..150 % [100].
- `smoothing` 0..100 % [40]: levigatura gaussiana della curva in frequenza, sigma da 1/6 di ottava (0 %) a 2 ottave (100 %), logaritmica: `sigma = 1/6 * 12^(smoothing/100)` ottave.
- `lowFreq` 20..1000 Hz [40], `highFreq` 1..20 kHz [16 kHz] (logaritmici): la zona attiva della correzione.
- `maxGain` 3..24 dB [12].
- `phase` Linear / Minimum (lineare / minima) [Linear].
- `levelMatch` acceso/spento [acceso]: toglie la differenza media di livello nella zona attiva, così cambia solo il timbro.
- `outGain` -24..+24 dB [0].
- Più `mono` e il `bypass` dell'host. Indicatori (non parametri): picco di ingresso e di uscita, L/R.
- Non sono parametri ma sono salvati nello stato del plugin: le due curve (120 valori ciascuna, a passi di 0,01 dB), il tempo appreso per ciascuna e il nome del file di riferimento (vedi sotto).

Bus: ingresso stereo, uscita stereo, sidechain stereo opzionale (disattivato per default).

## Apprendimento

Le due curve sono lo stesso tipo di misura: lo spettro di potenza medio in 120 bande logaritmiche da 20 Hz a 20 kHz (rapporto costante di 1,059 tra le bande).

- Frame STFT di 4096 campioni fino a 50 kHz (8192 fino a 100 kHz, 16384 oltre), finestra di Hann, passo di mezzo frame, i due canali analizzati insieme (potenza mediata su L e R; con `mono` acceso, la media di L e R).
- I frame con RMS sotto -60 dBFS vengono ignorati, così silenzio e code non disturbano la misura. Il tempo appreso conta solo i frame usati.
- La potenza di ogni banda è la media dei bin FFT al suo interno; dove una banda è più stretta di un bin (sotto circa 200 Hz a 44,1 kHz) la potenza è interpolata tra i due bin più vicini. Le potenze si accumulano e il risultato è la loro media cumulativa in dB. Le bande oltre il 97 % della frequenza di Nyquist di un file a bassa frequenza di campionamento mantengono il valore dell'ultima banda esistente.
- Le somme non dipendono dalla dimensione del frame: l'apprendimento può continuare dopo un cambio di frequenza di campionamento e una curva appresa a una frequenza funziona a qualsiasi altra.
- `learnSource` misura l'ingresso prima dell'EQ. `learnReference` misura il sidechain se il bus è attivo (in LV2: dopo che ha portato un segnale, perché LV2 non distingue un sidechain non collegato dal silenzio), altrimenti l'ingresso. Spegnere e riaccendere un interruttore continua la stessa misura (media cumulativa); Azzera, Scambia, il caricamento di un file o di uno stato iniziano una misura nuova.
- Durante l'apprendimento la curva viene pubblicata circa ogni 100 ms, quindi la linea dell'EQ segue la misura.
- **Carica file di riferimento...**: un selettore (WAV, AIFF, FLAC; Ogg se la compilazione lo supporta) e un thread in background con `juce::AudioFormatManager`. Qualsiasi frequenza di campionamento; i primi 10 minuti sono analizzati con la stessa analisi e sostituiscono il riferimento. Il nome del file è mostrato e salvato nello stato finché il riferimento non viene sostituito. Gli errori (file illeggibile, troppo silenzioso o breve) sono mostrati nell'editor.
- Pulsanti: Azzera sorgente, Azzera riferimento, Scambia.

Le curve sono array di `std::atomic<float>` letti con un contatore di sequenza. Il thread audio non prende mai un lock: scrive la propria misura e salta una pubblicazione (riprovando al blocco successivo) se in quel momento sta scrivendo un altro thread.

## La curva di correzione

Per banda, in quest'ordine:

1. `D = riferimento - sorgente` in dB. Senza entrambe le curve la correzione è 0 ovunque.
2. Fuori da `lowFreq .. highFreq` la differenza è tenuta al valore del bordo della zona (così le bande lontane non tirano i bordi).
3. Con `levelMatch` si sottrae la media di `D` nella zona attiva.
4. Levigatura gaussiana in ottave (pesi rinormalizzati ai due estremi).
5. Dissolvenza a 0 fuori dalla zona: coseno rialzato su 1/3 di ottava sotto `lowFreq` e sopra `highFreq`.
6. Moltiplicata per `amount / 100`.
7. Limite morbido a +-`maxGain`: lineare fino al 60 % di `maxGain`, poi `ginocchio + (max - ginocchio) * tanh ((|x| - ginocchio) / (max - ginocchio))`. Una tanh semplice ridurrebbe già +6 dB a 5,5 dB con il valore predefinito di 12 dB, falsando la corrispondenza.

## Filtro

I due filtri hanno lo stesso numero di coefficienti: 4095 fino a 50 kHz, 16383 oltre (la risoluzione in Hz resta circa la stessa). Entrambi ricevono sempre l'ingresso; l'uscita è una dissolvenza di 20 ms tra i due, quindi cambiare `phase` non provoca mai scatti.

- **Linear (lineare)**: `LinearPhaseEq` (FIR simmetrico progettato per campionamento in frequenza, finestra Blackman-Harris, convoluzione a partizioni). Latenza: partizione + (coefficienti - 1) / 2 = 3071 campioni (69,6 ms a 44,1 kHz) fino a 50 kHz, 10239 campioni (106,7 ms a 96 kHz) oltre.
- **Minimum (minima)**: la stessa magnitudine, trasformata in un nucleo a fase minima con il cepstrum reale (FFT di almeno 4 volte i coefficienti, cepstrum ripiegato, esponenziale, ultimo 10 % dei coefficienti smorzato), eseguita con `PartitionedConvolver`. Latenza = solo la sua partizione: 512 campioni (11,6 ms a 44,1 kHz) fino a 50 kHz, 1024 campioni (10,7 ms a 96 kHz) oltre.
- La latenza dichiarata segue `phase` (subito sul thread dei messaggi, in modo asincrono se è l'host ad automatizzarla).
- I nuclei sono progettati da un thread di lavoro (mai sul thread audio) ogni volta che cambiano curve o impostazioni, e passati al thread audio con lo scambio con dissolvenza dei convolutori (un nucleo non ancora preso in carico fa attendere il progetto successivo al ciclo seguente di 12 ms).
- Senza entrambe le curve, o con curva piatta (amount 0), il nucleo è un impulso unitario e il plugin è un ritardo esatto pari alla latenza dichiarata.
- `mono`: L e R ricevono entrambi la media, un canale è copiato sull'altro, quindi le uscite sono identiche.
- Uscita: `outGain` (smorzato in 20 ms), limite +-32, valori non finiti ripuliti e stato azzerato.

## Interfaccia

Dimensione base 840 x 470, colore verde `#8FBF7A`. Grafico con sorgente (rame), riferimento (azzurro) e curva EQ applicata (verde), legenda, scala -24..+24 dB; sorgente e riferimento sono disegnati senza il loro livello medio comune, quindi si vedono solo forma e livello relativo. Indicatori IN / OUT. Pannello Apprendimento: due pulsanti che mostrano il tempo appreso (una barra si riempie in 30 s) e lampeggiano durante l'apprendimento, pulsanti Azzera, Scambia, Carica file di riferimento, nome del file o errore e un suggerimento. Pannello Curva di correzione: Quantità, Levigatura, Guad. max, Pareggia livello, Fase. Pannello Gamma e livello: Freq. bassa, Freq. alta, Uscita.

Preset: Default, Half Way, Gentle Broad, Detailed, Low Latency.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/eqmatch_tests.cpp`), i valori sono stampati. Generici: fuzz (con e senza sidechain), mono, bypass (entrambe le fasi), traduzioni, testo dei parametri, preset, editor (anche con le curve, inglese e italiano), andata e ritorno dello stato (con i due interruttori di apprendimento lasciati spenti, vedi sotto). Specifici: rumore bianco come sorgente e lo stesso rumore attraverso uno shelf alto di +6 dB a 5 kHz e una campana di -5 dB a 400 Hz come riferimento: curva ricostruita entro 1 dB da 60 Hz a 14 kHz (misurato 0,07 dB su 20 s); sorgente elaborata contro riferimento entro 1 dB in entrambe le fasi (circa 0,3 dB); appreso a una frequenza ed eseguito a un'altra (da 0,3 a 0,4 dB); il level match ignora uno scarto di +12 dB (curve identiche, livello d'uscita uguale); amount 0, nessuna curva e una sola curva sono un ritardo esatto (nullo sotto -100 dB, misurato esatto); andata e ritorno dello stato delle curve (0,005 dB, la quantizzazione del formato); caricamento da un WAV scritto dal test, a un'altra frequenza, mono a 22,05 kHz, file illeggibili e silenziosi; sidechain come riferimento; apprendimento indipendente dalla dimensione dei blocchi; latenza dei due modi contro un impulso e contro un tono; latenza a fase minima inferiore a quella lineare; cambio di fase senza scatti; limiti (`maxGain`, zona, levigatura); risultati indipendenti dalla dimensione dei blocchi.

## Limiti noti

- La risoluzione in frequenza della correzione è limitata dal nucleo: circa 40 Hz (44,1 kHz) o 25 Hz (96 kHz) in basso, quindi dettagli molto stretti sotto 100 Hz vengono levigati. La fase lineare costa 70-107 ms di latenza; la fase minima ne ha 11 ma cambia la fase.
- Le curve sono misurate su materiale intero: un passaggio breve o molto diverso dà una curva diversa. La correzione è statica: non è un EQ dinamico.
- Il controllo generico dello stato del banco di test rende casuali tutti i parametri e confronta i valori vivi con quelli ripristinati; poiché una sessione ripristinata non riprende mai l'apprendimento (i due interruttori sono forzati a spento), `state_round_trip` è una copia di quel controllo che esclude i due interruttori.
- La soglia a -60 dBFS RMS è fissa. Con `mono` acceso anche il sidechain è sommato in mono.
- Cambiando curve o impostazioni mentre l'audio gira il filtro si aggiorna in circa 25-60 ms; durante un grande cambiamento il suono passa tra due nuclei con una dissolvenza di una partizione.
- `LinearPhaseEq.h` (libreria condivisa) produce un avviso `-Wswitch-enum` con GCC; l'inclusione è racchiusa in un pragma di diagnostica in `EQMatchEngine.h`.

I testi dell'interfaccia sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
