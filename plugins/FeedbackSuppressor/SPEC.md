<details open>
<summary><b>EN English</b></summary>

# Officina Feedback Suppressor (`Ofdb`)

Automatic acoustic feedback suppressor for live use. VST3 category Fx|Restoration, stereo, zero latency (the STFT only analyses; the audio passes through IIR filters). GPLv3, original code from public techniques.

**Detection.** A Hann STFT (2048 points, 4096 above 64 kHz, 75 % overlap) of the mono sum of the input. A bin is a candidate when it is a local maximum, above a -90 dBFS sine level, and its power exceeds the mean power of the bins 4-16 away on both sides by a threshold of `30 - 0.18 * sensitivity` dB (Setup mode: 4 dB lower). Live mode also requires that the peak is not decaying (at least half the power of 3 frames earlier). A peak must persist at the same bin (+-1) for 5 frames in Live mode, 3 in Setup mode (the "aggressive" mode). Live mode rejects peaks that belong to a harmonic series (another candidate at half the frequency, or at both 2x and 3x the frequency): these are musical, not feedback. The frequency is refined by a parabola on the log power of three bins.

**Notches.** Each detected peak gets a peaking IIR filter (`notchDepth` -3 to -40 dB, width `notchWidth` 1/80 to 1/5 octave) whose depth is ramped in at 400 dB/s. A peak that falls within the width of an existing notch only refreshes it. Up to `maxNotches` (4-24) are used; when full, Live mode replaces the unlocked notch seen longest ago, Setup mode ignores new peaks. Setup notches become fixed. Live notches that have not been seen for `release` (0.5-30 s) ramp out and are freed. `reset` clears all notches. The GUI lists active notches with frequency and depth; click locks (never released), right-click deletes. `gainOut` is applied after the filters; with `mono` the sum is filtered.

Parameter ids are in `src/FeedbackSuppressorIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; a 2.5 kHz sine growing from -60 to -15 dBFS over music-like noise is reduced by at least 20 dB within 300 ms of the end of the ramp (theory above 29 dB with depth -30 dB) and the notch lies within 5 Hz of 2.5 kHz; a sudden sine is notched in Setup mode; 10 s of broadband noise at the highest sensitivity creates no notch and the output is the input (zero latency, error below 1e-6); a sustained harmonic series of 233 Hz over noise creates no notch and passes unchanged; release in Live mode, lock, delete and reset; the notch limit is respected; latency is zero.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Feedback Suppressor (`Ofdb`)

Soppressore automatico di feedback acustico per uso dal vivo. Categoria VST3 Fx|Restoration, stereo, latenza zero (la STFT serve solo all'analisi; l'audio passa in filtri IIR). GPLv3, codice originale da tecniche pubbliche.

**Rilevamento.** STFT di Hann (2048 punti, 4096 sopra 64 kHz, sovrapposizione 75 %) della somma mono dell'ingresso. Un bin è candidato se è un massimo locale, sopra il livello di una sinusoide a -90 dBFS, e la sua potenza supera la potenza media dei bin a distanza 4-16 su entrambi i lati di una soglia di `30 - 0.18 * sensitivity` dB (modalità Setup: 4 dB in meno). In Live si richiede anche che il picco non stia calando (almeno metà della potenza di 3 frame prima). Il picco deve persistere sullo stesso bin (+-1) per 5 frame in Live, 3 in Setup (la modalità "aggressiva"). In Live vengono scartati i picchi di una serie armonica (un altro candidato a metà frequenza, oppure sia a 2x sia a 3x la frequenza): sono musicali, non feedback. La frequenza è raffinata con una parabola sulla potenza logaritmica di tre bin.

**Notch.** Ogni picco rilevato riceve un filtro IIR peaking (`notchDepth` da -3 a -40 dB, larghezza `notchWidth` da 1/80 a 1/5 di ottava) la cui profondità entra con una rampa di 400 dB/s. Un picco entro la larghezza di un notch esistente lo rinfresca soltanto. Si usano fino a `maxNotches` (4-24); quando sono pieni, Live sostituisce il notch non bloccato visto meno di recente, Setup ignora i nuovi picchi. I notch di Setup diventano fissi. I notch Live non visti per `release` (0,5-30 s) escono con una rampa e vengono liberati. `reset` cancella tutti i notch. La GUI elenca i notch attivi con frequenza e profondità; il clic li blocca (mai rilasciati), il clic destro li elimina. `gainOut` è applicato dopo i filtri; con `mono` viene filtrata la somma.

Gli id dei parametri sono in `src/FeedbackSuppressorIds.h`; tutti i plugin hanno anche `mono` e `bypass` dell'host.

**Test** (`tests/`, 44,1 e 96 kHz): controlli condivisi; una sinusoide a 2,5 kHz che cresce da -60 a -15 dBFS su rumore musicale viene ridotta di almeno 20 dB entro 300 ms dalla fine della rampa (teoria oltre 29 dB con profondità -30 dB) e il notch cade entro 5 Hz da 2,5 kHz; una sinusoide improvvisa viene filtrata in Setup; 10 s di rumore a banda larga alla massima sensibilità non creano notch e l'uscita è l'ingresso (latenza zero, errore sotto 1e-6); una serie armonica sostenuta di 233 Hz sul rumore non crea notch e passa invariata; rilascio in Live, blocco, eliminazione e reset; il limite di notch è rispettato; la latenza è zero.

</details>
