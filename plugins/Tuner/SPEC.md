<details open>
<summary><b>EN English</b></summary>

# Officina Tuner (`Otnr`)

A chromatic and instrument tuner you can read from across the room. The audio passes through untouched; a pitch detector listens to it and shows the note, the distance in cents, the frequency and, for instrument tunings, which string you are closest to.

## Parameters

Ids in `src/TunerIds.h`. Defaults in brackets.

- `reference` 430..450 Hz, step 0.1 [440]: the frequency of A4.
- `tuning`: Chromatic / Guitar / Guitar Drop D / Bass 4 / Bass 5 / Ukulele [Chromatic].
- `transpose` -6..+6 semitones, integer [0]: a capo. It moves the strings of the instrument tunings; in Chromatic it has no effect.
- `mute` on/off [off]: silences the output with a 10 ms fade; the tuner keeps listening.
- Plus `mono` and the host `bypass`. Meters (not parameters): input L/R, output L/R.

Strings (MIDI): Guitar E2 A2 D3 G3 B3 E4 (40 45 50 55 59 64); Guitar Drop D D2 A2 D3 G3 B3 E4; Bass 4 E1 A1 D2 G2; Bass 5 B0 E1 A1 D2 G2; Ukulele G4 C4 E4 A4 (re-entrant, listed in playing order).

## Audio path

Bit exact copy of the input (latency 0, reported as 0), except: `mute` (linear fade of 10 ms), the suite `mono` switch (when on, both outputs are `(L+R)/2`), non-finite input samples (replaced by 0) and a safety clamp at +-32. Bypass is the base class cross-fade. While bypassed the detector does not run (the base class skips the processing), so the display freezes and goes blank 2.5 s later.

## Detection

The detector (`libs/ofx_dsp/include/ofx/dsp/PitchDetector.h`, shared with future plugins) listens to `(L+R)/2`. If the two channels cancel (the mid signal is 10 dB below the louder channel, with hysteresis) the louder channel is used; the decision uses 50 ms energy averages, so it does not depend on the block size.

Detector: decimation to about 22 kHz (factor 2 at 44.1 kHz, 4 at 96 kHz, linear-phase FIR, alias below -90 dB), DC removal, window of 3 periods of 27.5 Hz (109 ms), a result every 20 ms. Normalised square difference computed with an FFT, first key maximum at least 0.9 of the highest, parabolic interpolation, then refinement on the multiples of the period (error divided by k). Voiced when clarity >= 0.8 (0.7 once voiced) and RMS above -60 dBFS. Range 27.5 Hz (A0) to 1400 Hz. Cost: about 0.5 % of one core (detector alone, 2 s of audio measured at both rates; the whole plugin about 0.5-0.6 %); details in the header.

Display value: median of the last 5 voiced results (in log frequency), then a one-pole smoothing of 60 ms that jumps at once when the new value differs by more than 60 cents. After the sound ends the last note stays for 1 s (counted from the last voiced result), then the display goes blank. A pause of more than 0.3 s between voiced results starts a new note (history cleared).

Chromatic: nearest semitone of the equal-tempered scale built on `reference`, cents relative to it. Instrument tunings: the nearest string (strings + `transpose`), cents relative to that string (it can exceed +-50). `Processor::getReading()` returns `{ active, midiNote, cents, hz, stringIndex }`, lock-free (sequence lock). Reading is also reported blank when the audio thread has not run for 2.5 s.

Note names: C C# D D# E F F# G G# A A# B in English, Do Do# Re Re# Mi Fa Fa# Sol Sol# La La# Si in Italian; the octave number follows the MIDI convention (A4 = 440 Hz, C4 = middle C).

## Display

Very large note name with octave, frequency and cents, a horizontal scale -50..+50 cents with a needle (green within +-3 cents, the green zone is always marked), arrows "too low / too high" lit outside +-3 cents, and a row of string chips for the instrument tunings with the nearest string lit (green when in tune, amber otherwise). Editor 560 x 340, accent green `#6FBF73`, input and output meters on the sides.

## Latency

0 samples.

## Known limits

- Monophonic: chords and several notes at once give no reliable reading.
- Lowest note 27.5 Hz; with Bass 5 a negative `transpose` (B0 lowered) goes below it and cannot be tuned. Highest 1400 Hz.
- A dominant second harmonic with a very weak fundamental (about 13 dB or more below, with little else) is read an octave high: the signal really is periodic at the octave. Normal instrument spectra, including a fundamental 30 dB below its harmonics, are read correctly.
- The first reading appears roughly 0.15 s after a note starts (window 109 ms plus the median of 3 results), and the display has the 60 ms smoothing; it is meant for tuning, not for fast note tracking.
- Detection stops while the plugin is bypassed (see above).

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Tuner (`Otnr`)

Un accordatore cromatico e per strumenti, leggibile anche da lontano. L'audio passa senza modifiche; un rilevatore di intonazione lo ascolta e mostra la nota, la distanza in cent, la frequenza e, per le accordature di strumento, la corda piu' vicina.

## Parametri

Id in `src/TunerIds.h`. Valori predefiniti tra parentesi.

- `reference` 430..450 Hz, passo 0,1 [440]: frequenza del La4.
- `tuning`: Chromatic / Guitar / Guitar Drop D / Bass 4 / Bass 5 / Ukulele [Chromatic] (nell'interfaccia in italiano: Cromatico, Chitarra, Chitarra Drop D, Basso 4, Basso 5, Ukulele).
- `transpose` da -6 a +6 semitoni, intero [0]: un capotasto. Sposta le corde delle accordature di strumento; in modalita' cromatica non ha effetto.
- `mute` on/off [off]: silenzia l'uscita con una dissolvenza di 10 ms; l'accordatore continua ad ascoltare.
- Piu' `mono` e il `bypass` dell'host. Indicatori (non sono parametri): ingresso L/R, uscita L/R.

Corde (MIDI): Chitarra Mi2 La2 Re3 Sol3 Si3 Mi4 (40 45 50 55 59 64); Chitarra Drop D Re2 La2 Re3 Sol3 Si3 Mi4; Basso 4 Mi1 La1 Re2 Sol2; Basso 5 Si0 Mi1 La1 Re2 Sol2; Ukulele Sol4 Do4 Mi4 La4 (rientrante, nell'ordine in cui si suonano).

## Percorso audio

Copia identica bit per bit dell'ingresso (latenza 0, dichiarata 0), con queste eccezioni: `mute` (dissolvenza lineare di 10 ms), l'interruttore `mono` della suite (se attivo entrambe le uscite sono `(L+R)/2`), campioni di ingresso non finiti (sostituiti da 0) e un limite di sicurezza a +-32. Il bypass e' la dissolvenza della classe base. Con il bypass attivo il rilevatore non gira (la classe base salta l'elaborazione): il display si ferma e si spegne dopo 2,5 s.

## Rilevamento

Il rilevatore (`libs/ofx_dsp/include/ofx/dsp/PitchDetector.h`, condiviso con i plugin futuri) ascolta `(L+R)/2`. Se i due canali si annullano (il segnale centrale e' 10 dB sotto il canale piu' forte, con isteresi) si usa il canale piu' forte; la scelta usa medie di energia su 50 ms, quindi non dipende dalla dimensione del blocco.

Rilevatore: decimazione a circa 22 kHz (fattore 2 a 44,1 kHz, 4 a 96 kHz, FIR a fase lineare, alias sotto -90 dB), rimozione della componente continua, finestra di 3 periodi di 27,5 Hz (109 ms), un risultato ogni 20 ms. Differenza quadratica normalizzata calcolata con la FFT, primo massimo chiave pari ad almeno 0,9 del piu' alto, interpolazione parabolica, poi affinamento sui multipli del periodo (errore diviso per k). Sonoro se chiarezza >= 0,8 (0,7 una volta sonoro) e RMS sopra -60 dBFS. Campo da 27,5 Hz (La0) a 1400 Hz. Costo: circa lo 0,5 % di un core (solo il rilevatore, 2 s di audio misurati a entrambe le frequenze; l'intero plugin circa 0,5-0,6 %); dettagli nell'header.

Valore mostrato: mediana degli ultimi 5 risultati sonori (in frequenza logaritmica), poi un filtro a un polo di 60 ms che salta subito se il nuovo valore differisce di oltre 60 cent. Quando il suono finisce l'ultima nota resta per 1 s (dall'ultimo risultato sonoro), poi il display si spegne. Una pausa di oltre 0,3 s tra risultati sonori inizia una nuova nota (storia azzerata).

Cromatico: semitono piu' vicino della scala temperata costruita su `reference`, cent relativi a quello. Accordature di strumento: corda piu' vicina (corde + `transpose`), cent relativi a quella corda (possono superare +-50). `Processor::getReading()` restituisce `{ active, midiNote, cents, hz, stringIndex }`, senza lock (sequence lock). La lettura risulta spenta anche se il thread audio non gira da 2,5 s.

Nomi delle note: in italiano Do Do# Re Re# Mi Fa Fa# Sol Sol# La La# Si, in inglese C C# D D# E F F# G G# A A# B; il numero di ottava segue la convenzione MIDI (La4 = 440 Hz, Do4 = Do centrale).

## Display

Nome della nota molto grande con ottava, frequenza e cent, una scala orizzontale da -50 a +50 cent con un ago (verde entro +-3 cent, la zona verde e' sempre segnata), frecce "troppo basso / troppo alto" accese oltre +-3 cent e, per le accordature di strumento, una fila di tasti-corda con la piu' vicina accesa (verde se intonata, ambra altrimenti). Editor 560 x 340, colore verde `#6FBF73`, indicatori di ingresso e uscita ai lati.

## Latenza

0 campioni.

## Limiti noti

- Monofonico: accordi e note simultanee non danno una lettura affidabile.
- Nota piu' grave 27,5 Hz; con Basso 5 un `transpose` negativo (Si0 abbassato) scende sotto questo limite e non si puo' accordare. Nota piu' acuta 1400 Hz.
- Una seconda armonica dominante con fondamentale debolissima (circa 13 dB o piu' sotto, con poco altro) viene letta un'ottava sopra: il segnale e' davvero periodico all'ottava. Gli spettri normali degli strumenti, anche con la fondamentale 30 dB sotto le armoniche, sono letti correttamente.
- La prima lettura compare circa 0,15 s dopo l'inizio della nota (finestra di 109 ms piu' mediana di 3 risultati) e il display ha il filtro di 60 ms: serve ad accordare, non a seguire note veloci.
- Il rilevamento si ferma con il plugin in bypass (vedi sopra).

</details>
