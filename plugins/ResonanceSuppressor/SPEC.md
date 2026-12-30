<details open>
<summary><b>EN English</b></summary>

# Officina Resonance Suppressor (`Orso`)

Finds and lowers frequencies that whistle, ring or sting, continuously: a ringing room mode, a harsh upper-mid peak in a voice, a metallic cymbal. It works on the spectrum, frame by frame, and only lowers the bins that stand out from their surroundings; broadband material (noise, normal music) is left alone.

## Parameters

Ids in `src/ResonanceSuppressorIds.h`. Defaults in brackets.

- `depth` 0..100 % [50]: how much of the excess is removed; 0 is an exact delay.
- `sharpness` 0..100 % [50]: width of the detector, 1/6 octave (0 %) to 1/24 octave (100 %); higher finds narrower resonances.
- `selectivity` 0..100 % [50]: how far above its surroundings a peak must stand before it is touched, 3 dB (0 %) to 12 dB (100 %).
- `notes` (Protect notes) [on]: a peak must also stand out from the peaks around it, so the partials of a held note are kept. Switch it off for cymbals and other sounds with many rings side by side, which would protect each other.
- `attack` 1..200 ms, logarithmic [15]: how fast the detector follows a rising level.
- `release` 10..1000 ms, logarithmic [120]: how fast it follows a falling level.
- `lowFreq` 20..2000 Hz, logarithmic [100] and `highFreq` 1000..20000 Hz, logarithmic [16000]: the zone where the plugin may act. Outside it the signal is untouched (gain exactly 1). The two limits can also be dragged in the spectrum (double click on a limit = default). Internally the high limit is never below 1.2 times the low one.
- `link` 0..100 % [100] (stereo): the reduction of each channel is blended with the larger of the two.
- `monitor`: Result / Removed [Result]; Removed plays what is taken away.
- `mix` 0..100 % [100]; `outGain` -24..+24 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input and output peak L/R.

## DSP

Stereo, one overlap-add STFT per plugin instance: Hann window, overlap 4, frame 2048 up to 50 kHz, 4096 up to 100 kHz, 8192 above (about 21-23 Hz per bin at every rate). The two channels travel in one complex transform (left real, right imaginary) and are separated by symmetry, so Link sees both spectra before any bin is changed. With every gain at 1 the output is the input delayed by one frame, in double precision.

Per frame and channel:

1. Bin power, smoothed in time per bin: rises with `attack`, falls with `release` (one-pole, per hop).
2. Narrow level Ln: that power averaged over 1/24 .. 1/6 octave (at least +-1 bin), in dB, by prefix sums.
3. Reference Lw: the log-average of Ln over +-0.75 octave around the bin, leaving out the centre +-1/6 octave (at least +-3 bins, the Hann main lobe). Both sides are averaged, so a spectral tilt cancels, and a side with fewer than two bins is not used. Because Lw averages the same narrowly smoothed level as Ln, noise gives an excess of 0 at every frequency without a correction constant.
   With `notes` on the reference is never below the neighbouring peaks: the bins at least 8 dB above their own surroundings (a steep penalty below that, so noise has none), from 3/4 octave below to 1.08 octaves above the bin without the same centre gap, compared after removing a fall of 6 dB per octave. The partials of a note stand far above the gaps between them but not above each other.
4. Excess = Ln - Lw - T, with T = 3 + 9 * selectivity dB.
5. Reduction = min (1.6 * depth * excess, 30 * depth) dB for a positive excess, with a 3 dB soft knee around 0.
6. Smoothing over frequency with the triangle 1-2-3-2-1 (covers the +-2 bins of a tone's main lobe), then Link, then the zone weight: 0 at each limit, 1 one third of an octave inside it (raised cosine). A zone narrower than two thirds of an octave simply never reaches 1.
7. Gain = 10^(-reduction/20) per bin; the overlap-add interpolates it between frames. Depth, sharpness, selectivity, link and the two limits move through a 20 ms smoother at the hop rate; mix, output gain and the monitor switch through a 20 ms ramp per sample. Results do not depend on the block size.

Removed = delayed input - result (after mix, before the output gain); Result + Removed gives the delayed input. Non-finite input becomes 0, input is limited to +-10000, the output to +-32, and a non-finite frame resets the engine.

## Latency

One frame: 2048 samples up to 50 kHz, 4096 up to 100 kHz, 8192 above, reported with `setLatencySamples`. The dry path (mix, Removed) is delayed by the same amount.

## GUI

Base size 760 x 440, accent rose #D97A8B. Spectrum on a log axis 20 Hz..20 kHz with the reduction hanging from the top (0..30 dB), the two zone limits (draggable, values shown), IN and OUT meters on its sides, the Listen choice, and three panels of knobs (Detection, Timing, Stereo and output). English and Italian.

## Tests

Run at 44.1 and 96 kHz (`tests/resonancesuppressor_tests.cpp`), values printed: depth 0 against the delayed input below -100 dB (measured -240 dB, i.e. bit exact); a 3.1 kHz tone 15.0 dB above the pink noise power of its third octave drops by 12 dB at depth 75 and 16 dB at depth 100 (required 8 dB); pink noise alone changes at most 0.3 dB in any third octave at depth 50 and 100 (limits 1 and 1.5 dB), white noise 0.4 dB; a 110 Hz saw and held notes with vibrato from 110 to 880 Hz at the default setting keep every one of their first ten harmonics (0.1 dB; without `notes` up to 15 dB were lost), while a harmonic raised by 18 dB drops by 9 to 12 dB at depth 75; outside the zone tones and noise change below 0.02 dB (limit 0.2 dB); Result + Removed equals the delayed input within 3e-8; mix, output gain, monitor switch without clicks, block size independence (identical output), Link, attack, upside-down limits; CPU 1.1 % of a core for stereo at 44.1 kHz; fuzz, state round trip, mono, bypass, latency, translations, parameter text, presets and editor render.

## Known limits

- Bins below about 6 bins (about 130 Hz at 44.1 kHz) have no reference on both sides of the bin, so very low resonances cannot be detected whatever `lowFreq` is; the frequency resolution (21.5 Hz per bin at 44.1 kHz) also limits how narrow a resonance can be told from its surroundings.
- A nearly pure tone (a flute, a sine pad) has no partials that protect it, so its fundamental can be lowered: raise `lowFreq` above it or lower `depth`. With `notes` on, a whistle close to louder partials is left alone.
- The tone test measures the tone within +-3 bins of a 16384-point analysis; the neighbouring noise inside the narrow notch (about 15 bins wide at the default sharpness) is lowered too.
- No attenuation is applied above `highFreq` even if the signal rings there: widen the zone.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Resonance Suppressor (`Orso`)

Trova e abbassa le frequenze che fischiano, risuonano o pungono, in modo continuo: un modo di risonanza della stanza, un picco aspro nelle medio-alte di una voce, un piatto metallico. Lavora sullo spettro, frame per frame, e abbassa solo i bin che spiccano rispetto a quelli vicini; il materiale a larga banda (rumore, musica normale) non viene toccato.

## Parametri

Id in `src/ResonanceSuppressorIds.h`. Valori predefiniti tra parentesi.

- `depth` 0..100 % [50]: quanta parte dell'eccesso viene tolta; 0 è un ritardo esatto.
- `sharpness` 0..100 % [50]: larghezza del rivelatore, da 1/6 di ottava (0 %) a 1/24 (100 %); più alta trova risonanze più strette.
- `selectivity` 0..100 % [50]: di quanto un picco deve superare l'intorno prima di essere toccato, da 3 dB (0 %) a 12 dB (100 %).
- `notes` (Proteggi le note) [acceso]: un picco deve sporgere anche rispetto ai picchi vicini, così le armoniche di una nota tenuta restano. Va spento per piatti e altri suoni con molte risonanze vicine, che si proteggerebbero a vicenda.
- `attack` 1..200 ms, logaritmico [15]: velocità con cui il rivelatore segue un livello che sale.
- `release` 10..1000 ms, logaritmico [120]: velocità con cui segue un livello che scende.
- `lowFreq` 20..2000 Hz, logaritmico [100] e `highFreq` 1000..20000 Hz, logaritmico [16000]: la zona in cui il plugin può agire. Fuori il segnale resta intatto (guadagno esattamente 1). I due limiti si possono anche trascinare nello spettro (doppio clic su un limite = valore predefinito). Internamente il limite alto non è mai sotto 1,2 volte quello basso.
- `link` 0..100 % [100] (stereo): la riduzione di ogni canale viene mescolata con la maggiore delle due.
- `monitor`: Result / Removed [Result]; Removed fa sentire ciò che viene tolto.
- `mix` 0..100 % [100]; `outGain` -24..+24 dB [0].
- Più `mono` e il `bypass` dell'host. Misuratori (non parametri): picco di ingresso e di uscita L/R.

## DSP

Stereo, una STFT a sovrapposizione per istanza: finestra di Hann, sovrapposizione 4, frame di 2048 campioni fino a 50 kHz, 4096 fino a 100 kHz, 8192 oltre (circa 21-23 Hz per bin a ogni frequenza di campionamento). I due canali viaggiano in una sola trasformata complessa (sinistro reale, destro immaginario) e si separano per simmetria, così Link vede entrambi gli spettri prima di cambiare qualunque bin. Con tutti i guadagni a 1 l'uscita è l'ingresso ritardato di un frame, in doppia precisione.

Per ogni frame e canale:

1. Potenza del bin, lisciata nel tempo bin per bin: sale con `attack`, scende con `release` (un polo, per hop).
2. Livello stretto Ln: quella potenza mediata su 1/24 .. 1/6 di ottava (almeno +-1 bin), in dB, con somme prefisse.
3. Riferimento Lw: media logaritmica di Ln su +-0,75 ottave attorno al bin, escludendo il centro +-1/6 di ottava (almeno +-3 bin, il lobo principale di Hann). Si mediano i due lati, quindi un'inclinazione dello spettro si compensa; un lato con meno di due bin non si usa. Poichè Lw media lo stesso livello lisciato di Ln, il rumore dà un eccesso 0 a ogni frequenza senza costante di correzione.
   Con `notes` acceso il riferimento non scende mai sotto i picchi vicini: i bin almeno 8 dB sopra ciò che li circonda (con una penalità ripida sotto, quindi il rumore non ne ha), da 3/4 di ottava sotto a 1,08 ottave sopra il bin, con lo stesso vuoto centrale, confrontati dopo aver tolto una discesa di 6 dB per ottava. Le armoniche di una nota sporgono molto rispetto ai vuoti tra una e l'altra, ma non rispetto alle altre armoniche.
4. Eccesso = Ln - Lw - T, con T = 3 + 9 * selectivity dB.
5. Riduzione = min (1,6 * depth * eccesso, 30 * depth) dB per eccesso positivo, con un ginocchio morbido di 3 dB attorno a 0.
6. Lisciatura in frequenza con il triangolo 1-2-3-2-1 (copre i +-2 bin del lobo di un tono), poi Link, poi il peso della zona: 0 a ogni limite, 1 un terzo di ottava dentro (coseno rialzato). Una zona più stretta di due terzi di ottava non arriva mai a 1.
7. Guadagno = 10^(-riduzione/20) per bin; la sovrapposizione lo interpola fra i frame. Depth, sharpness, selectivity, link e i due limiti passano da un lisciatore di 20 ms alla frequenza degli hop; mix, guadagno di uscita e commutatore del monitor da una rampa di 20 ms campione per campione. I risultati non dipendono dalla dimensione del blocco.

Removed = ingresso ritardato - risultato (dopo il mix, prima del guadagno di uscita); Result + Removed dà l'ingresso ritardato. Un ingresso non finito diventa 0, l'ingresso è limitato a +-10000, l'uscita a +-32 e un frame non finito azzera il motore.

## Latenza

Un frame: 2048 campioni fino a 50 kHz, 4096 fino a 100 kHz, 8192 oltre, comunicata con `setLatencySamples`. Il percorso dry (mix, Removed) è ritardato dello stesso valore.

## Interfaccia

Dimensione base 760 x 440, colore rosa #D97A8B. Spettro su asse logaritmico 20 Hz..20 kHz con la riduzione appesa in alto (0..30 dB), i due limiti della zona (trascinabili, con i valori), misuratori IN e OUT ai lati, la scelta Ascolta e tre pannelli di manopole (Rilevamento, Tempi, Stereo e uscita). Inglese e italiano.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/resonancesuppressor_tests.cpp`), con i valori stampati: depth 0 contro l'ingresso ritardato sotto -100 dB (misurato -240 dB, cioè identico bit per bit); un tono a 3,1 kHz 15,0 dB sopra la potenza del rumore rosa del suo terzo di ottava scende di 12 dB con depth 75 e di 16 dB con depth 100 (richiesti 8 dB); il solo rumore rosa cambia al massimo 0,3 dB in ogni terzo di ottava con depth 50 e 100 (limiti 1 e 1,5 dB), il rumore bianco 0,4 dB; una sega a 110 Hz e note tenute con vibrato da 110 a 880 Hz, con le impostazioni predefinite, mantengono tutte le prime dieci armoniche (0,1 dB; senza `notes` si perdevano fino a 15 dB), mentre un'armonica alzata di 18 dB scende di 9-12 dB con depth 75; fuori dalla zona toni e rumore cambiano meno di 0,02 dB (limite 0,2 dB); Result + Removed uguale all'ingresso ritardato entro 3e-8; mix, guadagno di uscita, commutazione del monitor senza scatti, indipendenza dalla dimensione del blocco (uscita identica), Link, attack, limiti invertiti; CPU 1,1 % di un core in stereo a 44,1 kHz; fuzz, salvataggio dello stato, mono, bypass, latenza, traduzioni, testo dei parametri, preset e disegno dell'editor.

## Limiti noti

- I bin sotto circa 6 non hanno un riferimento da entrambi i lati (circa 130 Hz a 44,1 kHz): le risonanze molto basse non si rilevano qualunque sia `lowFreq`; anche la risoluzione in frequenza (21,5 Hz per bin a 44,1 kHz) limita quanto stretta può essere una risonanza distinguibile dall'intorno.
- Un tono quasi puro (un flauto, un pad sinusoidale) non ha armoniche che lo proteggono, quindi la fondamentale può scendere: alza `lowFreq` sopra di essa o abbassa `depth`. Con `notes` acceso un fischio vicino ad armoniche più forti non viene toccato.
- Il test del tono misura il tono entro +-3 bin di un'analisi a 16384 punti; anche il rumore vicino dentro la stretta tacca (circa 15 bin con la nitidezza predefinita) viene abbassato.
- Sopra `highFreq` non si applica nessuna attenuazione anche se il segnale risuona lì: allarga la zona.

Testi dell'interfaccia in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
