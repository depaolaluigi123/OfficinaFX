[English](SPEC.md) | **Italiano**

# Officina Audio to MIDI (`Oa2m`)

Trasforma in note MIDI quello che suona una chitarra o un basso, una nota alla volta o ad accordi. In **Studio** l'audio passa (o viene zittito) ritardato della latenza dichiarata e ogni evento MIDI è messo sul vero attacco più quella latenza: dopo la compensazione dell'host le note stanno sull'audio. In **Dal vivo** nulla viene ritardato (latenza 0) e ogni nota parte appena è riconosciuta.

## Parametri

Identificatori in `src/AudioToMidiIds.h`. Tra parentesi i valori predefiniti.

- `mode` Mono / Poly [Poly].
- `instrument` Chitarra / Basso [Chitarra]: estensione (chitarra Re2..Mi6, basso Re1..Sol4, MIDI 38..88 e 26..67) e analisi.
- `rangeLow`, `rangeHigh`: Auto o una nota [Auto].
- `response` Dal vivo / Studio [Dal vivo]. Dal vivo ascolta 45 ms dopo l'attacco (basso 70 ms) prima di dare il nome alla nota. La latenza dichiarata è 0, quindi il ritardo reale si sente: misurato su musicisti registrati, dalla pennata al note on, mediana da 41 a 45 ms sulla chitarra (9 note su 10 entro 64 ms) e 89 ms sul basso (9 su 10 entro 116 ms), più i buffer audio dell'host. Studio ascolta 0,4 s (latenza dichiarata circa 413 ms): meno note sbagliate, attacchi sulla pennata.
- `sensitivity` 0..100 % [50]: più alta trova note più deboli e più note fantasma.
- `gate` -80..-20 dB [-60]: sotto questo livello non parte nessuna nota.
- `minLength` 0..250 ms [30]: il note off non parte mai prima di questo tempo dal note on.
- `retrigger` 0..100 % [50]: quanto facilmente una nuova pennata su una nota che suona diventa una nuova nota.
- `maxNotes` 1..6 [6] (basso al massimo 4).
- `release` 12..60 dB [34]: la nota finisce quando scende di tanto sotto il suo picco.
- `velocityMode` Dinamica / Fissa [Dinamica], `fixedVelocity` 1..127 [100], `velocityCurve` -100..100 % [0], `dynamics` 0..100 % [100]: in Dinamica, velocity = 100 + dynamics x (127 x forza^curva - 100).
- `octave` -2..+2, `semitone` -12..+12 [0].
- `channel` 1..16 o "Uno per voce" [1]; con uno per voce ogni nota che suona prende il primo canale libero da 1 a 6.
- `bend` acceso/spento [spento], `bendRange` 1..24 semitoni [2]. In Mono si seguono bending e vibrato; in Poly solo con un canale per voce. L'estensione è inviata anche come RPN 0 prima della prima nota di un canale.
- `quantise` Off, 1/4 .. 1/32 con terzine [Off], `strength` 0..100 % [100]. **Si quantizza solo il file esportato**, non il flusso in tempo reale (una nota in ritardo si potrebbe anticipare solo entro la latenza). Gli inizi si spostano verso la griglia e le durate restano.
- `tuning` La4 430..450 Hz [440]; l'interfaccia mostra anche il riferimento rilevato dalle ultime note.
- `audio` Passa / Muto [Passa].
- `midiTiming` (Tempi MIDI) Auto / Standard / Anticipati [Auto]. Anticipati invia ogni messaggio in anticipo della latenza dichiarata, per gli host che ritardano di tanto l'uscita MIDI di un plugin; Auto lo fa solo per il VST3 in Reaper. Se in Reaper si disattiva la compensazione del ritardo, scegliere Standard.
- Più `mono` (in uscita i due canali sommati; l'analisi ascolta sempre la somma) e il `bypass` dell'host, che chiude tutte le note.

Preset: Default, Guitar Chords (poly, studio), Guitar Solo (mono, dal vivo), Bass Line (mono, basso).

## Flusso MIDI

Un note off parte solo per una nota accesa, un note on per una nota ancora accesa è preceduto dal suo off, e tutte le note si chiudono (e il bend torna al centro) con bypass, reset dell'host e cambi di modalità, strumento, risposta, tempi MIDI, trasposizione, canale o bend.

## Ultima registrazione

Le note inviate vengono conservate (ultimi 10 minuti); una nuova registrazione parte all'avvio del trasporto o con Cancella. "Trascina MIDI" scrive un file .mid nella cartella temporanea e lo trascina fuori; "Salva MIDI..." chiede il nome. Il file ha una traccia, 960 tick al quarto, il tempo e il metro dell'host (presi all'inizio della registrazione; i cambi di tempo successivi non sono seguiti) e la posizione dell'inizio nella battuta.

## Interfaccia

Piano roll degli ultimi 8 secondi (colore = velocity) con la tastiera che illumina le note che suonano, il nome della nota o dell'accordo (maggiore, minore, 5, 7, maj7, m7, sus2, sus4, dim, aug, add9, con il basso dopo la barra), il livello d'ingresso con la soglia e i controlli in riquadri.

## Riconoscimento

`ofx/dsp/PolyPitchDetector` (condiviso): l'ingresso è decimato a circa 12 kHz; ogni 8 ms gli spettri degli ultimi 40, 90 e 220 ms vengono letti sulle sub-armoniche e armoniche di ogni nota da una piccola rete neurale nostra (una rete uguale per tutte le note, poi una che guarda le note armonicamente vicine), che propone le note. Una seconda piccola rete esamina ogni proposta e come si è sviluppata dall'attacco, e la accetta o la scarta, sia per le note nuove sia per la ripennata di una nota che suona. Con l'ascolto lungo di Studio la nota viene decisa presto, trattenuta e giudicata di nuovo 0,4 s dopo l'attacco. Le reti sono state addestrate su audio sintetizzato dagli script in `libs/ofx_dsp/training` e su registrazioni pulite elencate lì. Il risultato non dipende dalla dimensione dei blocchi.

Mono è lo stesso rilevatore limitato a una nota. Con il bend attivo usa invece `ofx/dsp/PitchDetector` con un rilevatore di attacchi: nota nuova dopo un attacco, o senza se l'altezza fa un salto (hammer-on, pull-off, slide), e i movimenti graduali diventano pitch bend.

Studio analizza ciò che sente quando è selezionato: una registrazione fatta in Dal vivo viene esportata con le note Dal vivo.

## Limiti

- Accordi: aspettarsi qualche nota in più sbagliata (di solito la stessa nota due volte, un'armonica o una nota vicina), di più con un tocco debole, stoppato o distorto. Funziona meglio il segnale pulito dei pickup; mettere il plugin prima degli effetti.
- A corde pennate a pochi ms l'una dall'altra può essere dato l'attacco della prima.
- Le note molto gravi sono meno affidabili del registro medio.
- Mono con il bend attivo usa un altro inseguitore, molto meno preciso sul suonato vero: lascia il bend spento se i bend non servono.
