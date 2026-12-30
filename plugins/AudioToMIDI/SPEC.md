<details open>
<summary><b>EN English</b></summary>

# Officina Audio to MIDI (`Oa2m`)

Turns what a guitar or a bass plays into MIDI notes, one at a time or in chords. In **Studio** the audio goes through (or is muted) delayed by the reported latency and every MIDI event is placed on its true attack plus that latency, so that after the host's delay compensation the notes sit on the audio. In **Live** nothing is delayed (latency 0) and each note is sent as soon as it is known.

## Parameters

Ids in `src/AudioToMidiIds.h`. Defaults in brackets.

- `mode` Mono / Poly [Poly].
- `instrument` Guitar / Bass [Guitar]: range (guitar D2..E6, bass D1..G4, MIDI 38..88 and 26..67) and analysis.
- `rangeLow`, `rangeHigh`: Auto or a note [Auto].
- `response` Live / Studio [Live]. Live listens 45 ms after an attack (bass 70 ms) before naming the note. Its latency is reported as 0, so its true delay is heard: measured on recorded players, from pick to note on, median 41 to 45 ms on guitar (9 in 10 within 64 ms) and 89 ms on bass (9 in 10 within 116 ms), plus the host's audio buffers. Studio listens 0.4 s (reported latency about 413 ms): fewer wrong notes, onsets on the pick.
- `sensitivity` 0..100 % [50]: higher finds softer notes and more ghosts.
- `gate` -80..-20 dB [-60]: nothing starts below this input level.
- `minLength` 0..250 ms [30]: a note off is never sent sooner than this after its note on.
- `retrigger` 0..100 % [50]: how readily a new pluck of a sounding note is taken for a new note.
- `maxNotes` 1..6 [6] (bass at most 4).
- `release` 12..60 dB [34]: a note ends this far below its peak.
- `velocityMode` Dynamic / Fixed [Dynamic], `fixedVelocity` 1..127 [100], `velocityCurve` -100..100 % [0], `dynamics` 0..100 % [100]: with Dynamic, velocity = 100 + dynamics x (127 x strength^curve - 100).
- `octave` -2..+2, `semitone` -12..+12 [0].
- `channel` 1..16 or "Per voice" [1]; per voice gives each sounding note the first free channel of 1..6.
- `bend` on/off [off], `bendRange` 1..24 semitones [2]. In Mono bends and vibrato are followed; in Poly only with one channel per voice. The range is also sent as RPN 0 before the first note of a channel.
- `quantise` Off, 1/4 .. 1/32 with triplets [Off], `strength` 0..100 % [100]. **Only the exported file is quantised**, not the live stream (a late note could be moved earlier only within the latency). Note starts move towards the grid and keep their length.
- `tuning` A4 430..450 Hz [440]; the editor also shows the reference heard from the last notes.
- `audio` Pass / Mute [Pass].
- `midiTiming` Auto / Standard / Early [Auto]. Early sends every message ahead by the reported latency, for hosts that delay a plugin's MIDI output by that latency; Auto does so only for the VST3 in Reaper. With delay compensation turned off in Reaper, choose Standard.
- Plus `mono` (the output is the two channels summed; the analysis always listens to their sum) and the host `bypass`, which ends every note.

Presets: Default, Guitar Chords (poly, studio), Guitar Solo (mono, live), Bass Line (mono, bass).

## Stream

A note off is only sent for a note that is on, a note on for a note that is still on is preceded by its off, and all notes are ended (and bends centred) on bypass, host reset and changes of mode, instrument, response, MIDI timing, transposition, channel or bend settings.

## Last take

The notes sent are kept (the last 10 minutes); a new take starts when the transport starts or with Clear. "Drag MIDI" writes a .mid file in the temporary folder and drags it out; "Save MIDI..." asks for a name. The file has one track, 960 ticks per quarter, the host's tempo and time signature (taken when the take starts; later tempo changes are not followed) and the place of the start inside its bar.

## Editor

Piano roll of the last 8 seconds (colour = velocity) with a keyboard that lights the sounding notes, the name of the note or chord (major, minor, 5, 7, maj7, m7, sus2, sus4, dim, aug, add9, with slash bass), input meter with the gate, and the controls in panels.

## Recognition

`ofx/dsp/PolyPitchDetector` (shared): the input is decimated to about 12 kHz; every 8 ms spectra over the last 40, 90 and 220 ms are read at every note's sub harmonics and harmonics by a small neural network of our own (one network shared by all notes, then one looking at harmonic neighbours), which proposes notes. A second small network looks at each proposal and at how it developed since the attack, and accepts or rejects it, both for new notes and for a new pluck of a sounding one. With the long look of Studio a note is decided early, held back, and judged again 0.4 s after its attack. The networks were trained on audio synthesised by the scripts in `libs/ofx_dsp/training` and on clean recordings listed there. The result does not depend on the block size.

Mono is the same detector limited to one note. With bend on it uses `ofx/dsp/PitchDetector` with an attack detector instead: a new note after an attack, or without one when the pitch steps (hammer-on, pull-off, slide), and gradual moves become pitch bend.

Studio analyses what is heard while it is selected: a take recorded in Live is exported with the Live notes.

## Limits

- Chords: expect some wrong extra notes (mostly the same note twice, and a harmonic or a neighbour), more with soft, muted or distorted playing. Clean signal from the pickups works best; put the plugin before effects.
- Strings strummed a few ms apart can be given the attack of the first one.
- Very low notes are less reliable than the middle register.
- Mono with bend on uses a different tracker that is much less accurate on real playing: keep bend off unless the bends matter.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
