[English](SPEC.md) | **Italiano**

# Officina Rig Chain (`Orig`)

**Per chitarra elettrica e basso.** Una catena completa in un solo plugin: fino a 16 pedali prima dell'ampli (8 posti se non ne scegli di più), un ampli (modello neurale), fino a 16 pedali in mandata / ritorno, una cassa. Senza nulla di caricato l'uscita è identica bit per bit all'ingresso. I picchi in uscita oltre +24 dBFS vengono piegati in modo da non superare mai +30 dBFS.

I pedali funzionano con entrambi gli strumenti. Drive per basso è fatto per il basso (le basse pulite restano sotto la distorsione), Sim. acustica per la chitarra elettrica. I pedali che seguono la nota (Armonizzatore, Synth chitarra, Feedback) arrivano al Mi basso di un basso a 4 corde (41 Hz), non al Si di un 5 corde (31 Hz).

## Catena

ingresso -> `pre1`..`pre16` -> ampli -> `loop1`..`loop16` -> cassa -> uscita

Ogni sezione mostra da 8 a 16 posti (8 di default, si scelgono con il pulsante POSTI). Ogni pedale occupa un posto, il Synth chitarra, i due EQ grafici e il Rotante due. Un numero più basso di quello che serve ai pedali viene rifiutato con un avviso che invita a rimuoverne prima qualcuno.

## Parametri

Id in `src/RigChainIds.h`. Valori predefiniti tra parentesi quadre.

- Per ogni posto `<s>` (`pre1`..`pre16`, `loop1`..`loop16`): `<s>.type` [Vuoto], `<s>.on` [acceso], `<s>.k1`..`<s>.k26` 0..1 [0,5; un pedale inserito prende i valori predefiniti del suo tipo]. Il significato delle manopole dipende dal tipo (tabella sotto, `src/PedalDefs.cpp`). L'ordine dei tipi fa parte delle sessioni salvate: i tipi nuovi si aggiungono solo in coda.
- Ampli: `ampOn` [acceso], `ampGain` 0..10 [5], `ampEqOn` [spento], `ampBass`, `ampMid`, `ampTreble` (usati solo con `ampEqOn`; spento è piatto), `ampLevel` -20..+20 dB [0].
- Più `mono` e il `bypass` dell'host.
- Proprietà dello stato (non parametri, mai toccate dai preset): `pre_places`, `loop_places`, `pre1_nam` .. `loop16_nam`, `amp_nam`, `cab_file` con i percorsi completi dei file, `editor_width`, `editor_height`. Un file mancante resta impostato ed è segnalato come mancante.

Inserendo un pedale dall'editor lo si accende con le manopole predefinite. L'automazione del tipo da parte dell'host non cambia le manopole.

## Pedali

| Tipo | Manopole |
|---|---|
| Accordatore | Diapason 430..450 Hz [440], Muto [No] |
| Noise Gate | Soglia -80..-20 dB [-55], Rilascio 20..500 ms |
| Compressore | Sustain, Attacco 1..50 ms, Tono, Livello |
| Boost | Boost 0..24 dB [6], Tono |
| Overdrive | Drive, Tono, Livello. A banda intera |
| Distorsore | Drive, Contorno, Tono, Livello |
| Fuzz | Fuzz, Tono, Livello |
| Wah | Modo Manuale / Auto / LFO, Posizione, Sensibilità/Velocità, Risonanza, Voce Moderna / Vintage. Moderna: picco 350..2200 Hz. Vintage: concentrata sui medi e vocale, 450..1500 Hz con più corsa al centro, picco più largo, un po' di corpo sotto, scura sopra |
| Octaver | Modo Mono/Poli [Mono], Ott. -1, Ott. -2, Diretto, Ott. +1 [0], Ott. +2 [0] (il motore di Officina Octaver: in Poli le ottave basse seguono gli accordi; le ottave alte lo fanno sempre) |
| Equalizzatore | Bassi, Medi, Frequenza medi 200..4000 Hz, Alti, Livello (+-15 dB) |
| Chorus | Velocità, Profondità, Tono, Mix |
| Flanger | Velocità, Profondità, Manuale, Feedback, Mix |
| Phaser | Velocità, Profondità, Feedback, Stadi 2 / 4 / 6 / 8 [4] (un notch ogni due stadi), Mix |
| Vibe | Velocità, Intensità, Modo Chorus / Vibrato, Livello |
| Vibrato | Velocità, Profondità, Forma Seno / Triangolare |
| Tremolo | Velocità, Profondità, Forma, Sincro No / 1/2 / 1/4 / 1/8 / 1/8T / 1/16, Stereo |
| Delay | Largo due posti. Tempo 20..2000 ms, Sincro Tap / Host, Feedback, Tono, Mix, Modo Singolo / Ping-pong / Eco a nastro / Eco a tamburo / Diffuso / Disco a olio, Suddivisione da 1/64 a 8 battute, intera, puntata e terzinata [1/4], Carattere Digitale / Analog drive / Timbro nastro / Analog BBD / LoFi (Analog BBD si scurisce fino a circa mezzo secondo di ritardo, poi resta com'è), Inverso, Modulazione (spenta), Velocità 0,05..10 Hz [0,5], Profondità 0..10 ms [2], Mono (spento; acceso: sinistra e destra si muovono insieme e la somma in mono non produce flanger); pulsante TAP e menu delle suddivisioni; menu per Modo e Carattere. La ripetizione è la suddivisione del battito dato da Tempo (Tap) o dal tempo dell'host (Host), al massimo 4 s. Il Carattere colora ogni ripetizione in Singolo, Ping-pong e Diffuso (diffusione fissa al 60 %) ed è disattivato negli altri tre. Inverso (solo Singolo e Ping-pong) riproduce le ripetizioni al contrario, due grani lunghi quanto il ritardo, dissolvenza di 30 ms. La modulazione è una sinusoide sul punto di lettura in ogni modo, il canale destro avanti di un quarto di ciclo. Eco a nastro ha quattro testine di lettura a 1/2, 1, 3/2 e 2 volte il tempo di ripetizione. Eco a tamburo (tamburo magnetico) ha due testine di registrazione, Corta e Lunga [Corta], al posto del menu Carattere, e quattro testine di lettura: dalla testina corta a 1/2, 1, 3/2 e 2 volte il tempo di ripetizione, da quella lunga a 5/2, 3, 7/2 e 4 volte (al massimo 8 s), con dissolvenza incrociata di 30 ms tra le due. In entrambi, per ogni testina Volume 0..100 % [100, 80, 65, 50] e Pan -100..100 [-50, +50, -50, +50; doppio clic = centro], nella vista "Testine" (un pulsante nella riga in basso, solo in questi due modi; sostituisce i menu e il gruppo della modulazione e si chiude al cambio di modo); in entrambi rientra nel loop solo l'ultima testina, prima del suo volume. Disco a olio ne ha due a 1/2 e 1 con una debole carica del giro precedente; il suo feedback è la loro media. Nelle tre macchine il tono si applica a ciò che viene registrato |
| Riverbero | Tipo Molla / Stanza / Plate brillante / Plate neutro / Plate caldo / Plate scuro / Sala / Fioritura / Digitale vintage / Camera / Ambiente / Chiesa / Gated / Non lineare / Inverso (menu), Decadimento, Tono, Mix. Gated e Non lineare sono inviluppi attivati da ogni nota: Decadimento stabilisce la finestra (0,08..2 s, 0,1..3 s). Inverso: Decadimento è la durata della crescita, 100..1500 ms |
| Pedale NAM | Guadagno 0..10; Bassi, Medi, Alti, Livello -20..+20 dB; un file `.nam` |

Altri pedali, per categoria del menu (gli id dei tipi seguono l'ordine di `PedalType`, dopo il Pedale NAM):

| Tipo | Manopole |
|---|---|
| **Dinamica** | |
| Limiter | Soglia -40..0 dB [-12], Rilascio 20..1000 ms, Uscita +-12 dB. Stereo collegato, senza latenza, tetto alla soglia |
| Multibanda | Bassi, Medi, Alti (quantità, 0 = nessuna), Uscita +-12 dB. Bande a 150 Hz e 1,6 kHz, 4:1; risposta piatta a 0 |
| Swell | Attacco 20..3000 ms, Sensibilità, Profondità |
| Volume | Volume, Minimo -80..0 dB, Curva Audio / Lineare. Identico bit per bit a 100 % |
| Transienti | Attacco, Sustain, Uscita (+-12 dB). Identico bit per bit a 0 |
| Riduttore rumore | Soglia -80..-20 dB [-55], Quantità. Espansore e passa-basso che si chiude da 12 a 1,5 kHz |
| **Saturazione** | |
| Treble booster | Spinta, Gamma (passa-alto 1,5 kHz..200 Hz), Livello, Tipo Standard / OC44 (Germanio) / OC71 (Germanio) / BC108 (Silicio) / JFET (Silicio) / MOSFET (Silicio) [Standard]. I tipi differiscono per frequenza del taglio, guadagno, curva di clipping, spostamento della polarizzazione e alti, a volume circa uguale; Standard è il suono delle versioni precedenti |
| Drive trasparente | Guadagno [0,35], Alti (+-12 dB), Livello. Un percorso pulito a banda intera con accanto un clipper basso e arrotondato |
| Drive grezzo | Drive, Tono (sposta un'enfasi sui medi 500 Hz..3,8 kHz), Voce Calda / Brillante, Livello. Le basse saturano meno dei medi |
| Distors. grezzo | Drive, Fuoco 300..4000 Hz, Quantità (0 = banda intera), Livello. Clipping duro che pende verso una banda |
| Fuzz sustain | Sustain, Tono, Livello, Versione Delta '70 / Ariete '73 / Classico '78 / Est '94 (la versione si sceglie da un pulsante con menu a sinistra del footswitch). Due stadi di clipping morbido e una rete di tono con un avvallamento sui medi; sustain lungo, senza gate |
| Overdrive a valvola | Drive, Bassi (+-12 dB, 100 Hz), Alti (+-12 dB, 2,5 kHz), Bias (fredda e tagliata .. centrata .. calda e compressa), Livello, Valvola 12AX7 / 12AT7 / 12AY7 / 12AU7 / 5751 / 6SN7 [12AX7]. Uno stadio di guadagno a limitazione morbida dentro uno stadio a triodo con due metà; banda intera |
| Fuzz a transistor | Fuzz, Bias (affamata con gate .. 5 .. verso la saturazione), Tono, Livello, Tipo AC128 (Germanio) / NKT275 (Germanio) / OC75 (Germanio) / BC108 (Silicio) / BC109 (Silicio) / 2N3904 (Silicio) [AC128]. Due stadi asimmetrici (tre per OC75) il cui punto di lavoro segue il livello; i tipi al germanio si puliscono di più quando il segnale cala |
| High gain | Drive, Bassi, Medi, Freq. medi 250..2500 Hz, Alti (+-15 dB), Livello. Due clipper, 100 Hz prima, 7 kHz dopo |
| Drive per basso | Drive, Miscela, Bassi, Alti (+-15 dB), Livello. Il percorso pulito è ritardato come quello saturato |
| Fuzz ottavato | Fuzz, Ottava (raddrizzatore a onda intera), Tono, Livello |
| Preamp | Drive, Bassi, Medi, Acuti (+-15 dB), Cassa No / Sì, Livello |
| Bit crusher | Bit 2..16, Velocità 500..48000 Hz, Tono, Mix. Senza sovracampionamento |
| Nastro | Drive, Wow, Tono, Usura (banda più stretta, senza fruscio), Livello |
| Feedback | Drive, Feedback, Intonazione Unisono / Ottava / Quinta, Tono, Livello. Una sinusoide cresce mentre si tiene una nota |
| **Filtri ed EQ** | |
| Filtro inviluppo | Modo passa basso / banda / alto, Direzione, Sensibilità, Frequenza 80..2000 Hz, Risonanza, Mix |
| Filtro vocale | Vocale (o, a, e), Modo Manuale / Auto / LFO, Sens/Vel., Mix |
| Filtro a passi | Schema, Velocità 1/4..1/32, Frequenza, Gamma (fino a 4 ottave), Risonanza, Mix. 8 passi |
| EQ grafico | 100, 200, 400, 800 Hz, 1,6, 3,2 kHz (+-15 dB). Identico bit per bit se piatto |
| EQ parametrico | Freq. 1, Guad. 1, Freq. 2, Guad. 2, Ampiezza, Livello. Identico bit per bit se piatto |
| Sim. acustica | Cassa Grande / Piccola / 12 corde, Livello cassa, Tavola, Livello |
| EQ chitarra, EQ basso | Due posti ciascuno. Bande 3..10 [7]; per ogni banda un cursore e una frequenza (Auto, oppure 20..20000 Hz), Livello; Escursione delle bande e del livello +-6..48 dB a passi di 6 [12]. Campane adattate alla risposta analogica; bit per bit identico se piatto |
| **Intonazione** | |
| Pitch shifter | Semitoni -24..+24 (interi), Fine +-50 ct, Mix, Tono |
| Armonizzatore | Tonica, Scala maggiore / minore / pentatonica / minore armonica, Intervallo, Mix, Tono |
| Risonatore | Nota base, Accordo, Decadimento, Tono, Mix |
| Synth chitarra | Due posti. Sub, Ottava, Voce (livelli); Onda Seno / Triang. / Dente sega / Quadra / Impulsi / Organo / Campana / Soffio; Onda sub Seno / Triang. / Dente sega / Quadra; Forma; Scordatura (fino a +-25 ct, un lato per parte); Filtro 60..12000 Hz, Tipo filtro Passa basso 12 / Passa basso 24 / Passa banda / Passa alto, Risonanza, Sensibilità (la pennata apre il filtro); Attacco 1..2000 ms, Sustain (0 segue la pennata, 100 tiene finché dura la nota), Rilascio 10..3000 ms; Glide 0..500 ms; Vel. LFO, Prof. LFO, LFO su Intonazione / Filtro / Forma / Volume; Mix (al 50 % entrambi a pieno livello). Modo Mono / Poli [Mono]; Ingresso Chitarra / Basso [Chitarra]. In Mono suona una nota alla volta; in Poli fino a 6 note (4 con Ingresso Basso) |
| **Modulazione** | |
| Rotante | Due posti. Velocità Freno / Lento / Veloce [Lento], scritta tra due frecce (la sinistra si ferma a Freno, la destra a Veloce); Lento 0,2..2 Hz [0,8], Veloce 3..10 Hz [6,7], Avvio e Frenata 0,05..5 s [0,3], Doppler 0..200 % [100], Drive, Bilanciamento, Distanza, Mix. Velocità e tempi sono quelli della tromba; il tamburo gira a 7/8 (lento) o 57/67 (veloce) della sua velocità e impiega 13/3 del tempo per arrivarci |
| Ring modulator | Frequenza 20..4000 Hz, Tono, Velocità LFO, Profondità LFO, Mix |
| Raddoppio | Scordatura 0..25 ct, Ritardo 5..100 ms, Feedback, Stereo, Mix. Voce sinistra in su, destra in giù |
| Auto pan | Velocità, Sincro, Forma, Ampiezza. Potenza costante; identico bit per bit ad ampiezza 0 |
| Ensemble | Velocità, Profondità, Voci 3 / 6, Tono, Mix |
| Slicer | Schema 1..8 (16 passi), Velocità, Profondità, Durata, Morbidezza |
| Allarga stereo | Ampiezza (50 % = invariato), Apertura, Taglio bassi. La somma mono non cambia mai |
| **Tempo** | |
| Multi delay | Tempo (ultima ripetizione), Sincro, Ripetizioni 2 / 3 / 4 / 6, Schema Regolare / Puntato / Crescente, Feedback, Mix, Carattere (come nel Delay, su ogni ripetizione e su ciò che torna nel loop), Ping-pong (le ripetizioni alternano sinistra e destra, ogni giro scambia i lati); TAP |
| Delay con pitch | Tempo, Sincro, Semitoni +-12, Feedback, Tono, Mix; TAP |
| Delay multibanda | Largo due posti. Bande divise a 200 Hz e 2 kHz; per banda Tempo 20..2000 ms [375 / 250 / 125], Feedback [30 %], Livello -24 (muto)..+12 dB; Mix [35 %]; per banda Sincro No / 1/2 .. 1/16 (al massimo 2 s); Carattere; Ping-pong (la banda media parte a destra). Guadagno del loop al massimo 0,95, limitazione morbida e blocco DC in ogni loop; con mix a 0 il segnale è identico |
| Shimmer | Decadimento, Shimmer, Intonazione +5a / +ott. / +2 ott., Tono, Mix |
| Stutter | Durata 1/4..1/32, Ogni 1 battuta / 1/2 / 1/4, Decadimento, Direzione, Mix |

## DSP

- I pedali ritmici (Filtro a passi, Slicer, Stutter) condividono `StepClock`: agganciato alla posizione dell'host in riproduzione, altrimenti al tempo dell'host (120 se manca).
- Pedali di intonazione: Pitch shifter, Armonizzatore e Delay con pitch usano `PitchShifter` di `ofx_dsp` (granulare); la voce trasposta è in ritardo di circa 23 ms ed entra 70 ms dopo un reset, il segnale diretto non è mai ritardato e la latenza dichiarata resta 0. Le note sono seguite da 40 Hz (Mi basso del basso). Raddoppio, Shimmer e la cassa a 12 corde usano `GrainShifter` (due testine, senza allineamento delle giunzioni: le righe in uscita cadono entro poche decine di hertz dall'intonazione esatta).
- Le onde del Synth chitarra sono limitate in banda (e lavorano a frequenza doppia sotto gli 80 kHz); una nota parte quando due analisi di intonazione concordano, tipicamente 25 ms dopo la pennata (45..60 ms sulle corde basse di un basso); Armonizzatore, Feedbacker, Synth in Mono e il divisore dell'Octaver prendono l'intonazione dallo stesso inseguitore di note. L'ottava alta dell'Octaver è un banco di 81 filtri passa-banda che raddoppia la fase di ogni banda, così gli accordi restano riconoscibili.
- EQ grafici: le frequenze predefinite sono a ottave per il solito gruppo per chitarra (7 bande, 100 Hz .. 6,4 kHz) e seguono quello per basso (50 Hz .. 10 kHz) per EQ basso. Il Q di una campana segue la distanza dalle vicine. Con gruppi irregolari o molto fitti la somma di guadagni uguali ondula (circa 2..3 dB con 8..10 bande per chitarra, di più per EQ basso). Cambiando il numero di bande la curva resta e le frequenze tornano ad Auto.
- Synth chitarra in Poli: le note vengono da `PolyPitchDetector` di `ofx_dsp` (ascolto in anticipo di 30 ms per chitarra, 40 ms per basso), ogni voce ha i propri oscillatori, filtro e inviluppo; il segnale diretto non è ritardato. In Mono il rilevatore polifonico non gira. Ingresso sceglie l'estensione del rilevatore Mono (Chitarra da 70 Hz, Basso da 40 Hz).
- Tra i pedali aggiunti solo Fuzz a transistor, Overdrive a valvola, Treble booster, Drive trasparente, Drive grezzo, Distors. grezzo, Fuzz sustain, High gain, Drive per basso, Fuzz ottavato, Preamp e Nastro sono sovracampionati 4x e dichiarano una latenza.
- I pedali sono piccole classi (`src/Pedal.h`). Overdrive, distorsore e fuzz lavorano con sovracampionamento 4x. L'overdrive è un clipper morbido dopo un passa-alto a 720 Hz, in parallelo al segnale pulito, seguito da un passa-basso a 24 dB/ottava; il distorsore è un clipper duro con un contorno sui medi; il fuzz sono due stadi asimmetrici con un gate leggero.
- Ogni posto è gestito da `PedalSlot`: un tipo nuovo viene costruito su un thread di servizio e inserito senza lock (subito durante il rendering offline), con una dissolvenza di 10 ms in uscita e in entrata passando per il silenzio. Lo spegnimento dissolve in 10 ms verso il segnale diretto ritardato della latenza del pedale; un pedale spento non viene elaborato e alla riaccensione riparte da zero (20 ms di preparazione).
- Ampli e pedale NAM: guadagno, modello (`NamSlot` di `ofx_rig`), passa-alto a 5 Hz contro la componente continua, controllo toni a tre bande, livello. Ogni posto ha il proprio file.
- Cassa: i `.nam` vanno a un modello, `wav aif aiff flac ogg` alla risposta all'impulso (`IrSlot`).

## Latenza

È la somma dei pedali di saturazione (sovracampionamento), dei modelli che lavorano a una frequenza diversa da quella dell'host (ricampionamento) e del modello di cassa. Non dipende da alcun interruttore. Si aggiorna durante il funzionamento quando cambia un tipo o un file (controllata 10 volte al secondo e a file caricato).

## Editor

1120x720 per una nuova istanza; la finestra si ridimensiona liberamente (da 840x540 a 4160x1440). La scala è la minore tra larghezza / 1120 e altezza / 720; la larghezza in più allarga le due sezioni dei pedali e l'ampli, fino a 2080 (tutti i 16 posti in vista senza scorrere), e oltre resta margine. La finestra non si ridimensiona mai da sola; la sua misura è salvata con la sessione (non è un parametro e non fa parte dei preset). Tre righe: prima dell'ampli, ampli, mandata / ritorno con la cassa. Il riquadro "+" apre il menu per categorie. Clic destro su un pedale: sposta a sinistra o a destra, sposta nell'altra sezione, sostituisci, rimuovi. I pedali si possono trascinare tra posti e sezioni. Una riga con più posti di quanti ne entrano scorre, e segue il pedale trascinato. POSTI accanto a ogni riga sceglie da 8 a 16. L'ampli ha un interruttore EQ (spento di default, con le manopole attenuate). Il riquadro del Synth chitarra è largo due posti, come quello del Rotante: sopra le cinque manopole del motore, sotto Drive, Bilanciamento, Distanza e Mix, poi la velocità con le sue frecce. Il riquadro del Delay è largo due posti: sopra Tempo, Feedback, Tono e Mix; a sinistra Modo, Carattere e Inverso, a destra il gruppo Modulazione; a sinistra del footswitch il menu delle suddivisioni e Sincro, a destra TAP. Anche il riquadro del Delay multibanda è largo due posti. Ogni menu resta dentro la finestra. Treble booster, Fuzz a transistor e Overdrive a valvola hanno a sinistra del footswitch un pulsante per il transistor o la valvola. Gli EQ grafici mostrano i cursori con le frequenze sotto; una frequenza si cambia trascinando, con la rotella o scrivendola, e torna ad Auto con un doppio clic.

## Preset

Default (vuoto), Blues Drive, Ambient Clean, Funk. Senza file.

## Test

`tests/`, eseguiti a 44,1 e 96 kHz: catena vuota bit per bit, leggi delle manopole, file (mancanti, non validi, di tipo sbagliato, salvataggio e ripristino dello stato), inserimento / rimozione / spostamento, latenza verificata con un impulso e bypass, latenza aggiornata durante il funzionamento, cambi di tipo durante l'elaborazione, fuzz, stato, mono, reset, dimensioni dei blocchi, traduzioni, testi dei parametri, preset, editor, CPU di una catena completa e misure di ogni famiglia di pedali (guadagno e armoniche delle saturazioni, gate, rapporto del compressore, bande dell'equalizzatore, picco del wah, tempi del delay, escursione di vibrato e chorus, notch del phaser, velocità del tremolo, accordatore, octaver (una verifica fisica per ogni pedale aggiunto in `tests/pedal_new_tests.cpp`; `eq_tests.cpp`, `character_tests.cpp` e `poly_tests.cpp` per gli EQ grafici, i tipi di transistor e valvola e il modo Poli, con il volume a impostazioni predefinite e la CPU di ogni pedale)). I modelli di prova sono scritti dai test stessi.

## Limiti noti

- Spostando un pedale NAM il suo file viene ricaricato nel nuovo posto: per un attimo quel posto lascia passare il segnale invariato.
- Il cambio di tipo di un pedale passa per un breve silenzio.
- Le code di delay e riverbero si interrompono quando il pedale viene spento.

I testi dell'interfaccia sono in inglese e italiano. Licenza: GPLv3, codice originale basato su tecniche pubbliche.
