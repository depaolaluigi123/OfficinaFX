[English](SPEC.md) | **Italiano**

# Officina Synth

Un sintetizzatore polifonico. Ogni suono è generato per calcolo: non ci sono campioni. È uno strumento (ingresso MIDI,
uscita stereo) che mantiene l'ingresso stereo della suite come sorgente facoltativa, muta se non richiesta.

## Voci ed esecuzione
Da 1 a 16 voci (predefinite 8), modi Poli, Mono, Legato; priorità all'ultima nota, alla più bassa o alla più alta;
glide a tempo costante, sempre o solo tra note legate; unisono da 1 a 7 copie con scordatura (fino a +-50 cent) e
ampiezza stereo. Una voce rubata sfuma in 3 ms prima che parta la nuova nota. Il pitch bend (estensione da 0 a 48
semitoni) è **per canale MIDI**, come la pressione di canale, la rotella e il pedale sustain; l'aftertouch polifonico è
per tasto. Canale MIDI Tutti o da 1 a 16. Sono rispettati all notes off, all sound off e reset controller. Curva della
dinamica Lineare, Morbida o Dura e quanta arriva al volume. Accordatura +-100 cent. Il MIDI è preciso al campione.

## Sorgenti (ognuna con il suo interruttore)
* **Oscillatori da 1 a 3**: sinusoide, triangolare, dente di sega, impulso, barre d'organo, campana FM, vocale, tre
  tavole d'onda (mobile, digitale, cava), super sega, rumore intonato. Forma (larghezza dell'impulso, seconda sega,
  armoniche o posizione nella tavola), ottava, semitoni, fine, livello, pan, fase iniziale, ripartenza, segue tasti.
* **Incroci**: sync duro (l'oscillatore 1 è fatto ripartire dal 2), modulazione di frequenza 2 su 1 e 3 su 1 (applicata
  alla fase), anello 1 x 2.
* **Sub**: sinusoide, triangolare o quadra, una o due ottave sotto. **Rumore**: bianco, rosa, colorato (passa-basso o
  passa-alto). **Corda**: una raffica di rumore in una linea di ritardo (decay, brillantezza, punto di pizzico, ottava).
* **Ingresso**: l'ingresso audio del plugin, con un livello (predefinito Spento), se si vuole attraverso il filtro 1.

Le tavole sono calcolate una volta per sintesi additiva, a livelli di mezza ottava, così nessuna armonica supera metà
della frequenza di campionamento.

## Filtri
Due filtri: passa-basso 12/24, passa-alto 12/24, passa-banda, elimina-banda, pettine, formanti, a scala (quattro poli
con saturazione); taglio, risonanza, drive, inseguimento della tastiera e quantità dell'inviluppo 2 (fino a 8 ottave).
Collegamento: in serie, in parallelo o per sorgente (filtro 1, filtro 2, entrambi o diretto).

## Modulazione
Inviluppo di volume e inviluppi 2 e 3 (ritardo, attacco, tenuta, decay, sustain, rilascio, curva). Quattro LFO
(sinusoide, triangolare, due denti di sega, quadra, sample and hold, casuale morbido; liberi o sincronizzati al tempo
con valori puntati e terzine; per voce o comuni; entrata graduale; una volta sola). Una matrice di 12 posti (sorgente,
quantità, destinazione, tramite) con inviluppi, LFO, dinamica, tasto, rotella, aftertouch, pitch bend, casuale e
quattro manopole macro. Le quantità sull'intonazione sono al quadrato (+-48 semitoni al massimo), sul taglio +-8
ottave. La modulazione è aggiornata ogni 16 campioni; l'inviluppo di volume a ogni campione. Gli effetti seguono gli
LFO comuni, le macro e la voce più recente.

## Arpeggiatore
Su, giù, su e giù, casuale, come suonate, accordo; da 1 a 4 ottave; cadenza sincronizzata al tempo con swing e durata;
fino a 16 passi, ognuno nota, legatura o pausa, con la sua dinamica; mantieni. Segue la posizione del brano quando
l'host suona, altrimenti va con il proprio tempo.

## Effetti
Drive (morbido, duro, ripiegato, asimmetrico; sovracampionato), EQ a tre bande, chorus / ensemble, phaser, flanger,
tremolo / auto pan, cassa rotante (lenta, veloce, ferma, con l'inerzia di tromba e rotore dei bassi), delay
(sincronizzato o libero, ping-pong, al massimo 4 s), riverbero, compressore, ampiezza stereo e un limiter che resta
ultimo. Ognuno ha un interruttore (con dissolvenza); l'ordine dei primi undici si cambia con le frecce o trascinando un
titolo ed è salvato in undici parametri (una scelta ripetuta lascia il posto all'effetto mancante).

## Editor
Una manopola mostra il valore al posto del nome mentre ci si passa sopra o la si trascina; il clic destro permette di
scriverlo, il doppio clic torna al predefinito, Ctrl+trascinamento regola di fino.

## Preset
Default, Warm Pad, Bass, Lead, Pluck, Bell, Organ, Strings, Brass, Keys, Arp, Texture.

## Limiti
L'aliasing delle onde semplici resta sotto -60 dB fino alla nota 96, quello di FM, anello, sync duro e super sega sotto
-50 dB (FM, anello e onde morbide in sync sono calcolati sovracampionati quattro volte; un modulatore diverso da
sinusoide o triangolare è ammorbidito oltre la 4a armonica e la sua profondità è limitata sulle note alte). La profondità della campana si riduce sulle note alte per
restare pulita. I tempi di delay sincronizzati a un tempo lento si fermano a 4 s. Non viene
dichiarata alcuna latenza.
