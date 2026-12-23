[English](SPEC.md) | **Italiano**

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
