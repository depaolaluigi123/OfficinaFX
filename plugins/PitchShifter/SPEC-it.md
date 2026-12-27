[English](SPEC.md) | **Italiano**

# Officina Pitch Shifter (`Opit`, Fx|Pitch Shift)

Pitch shifter con fino a 6 voci di armonia che possono seguire una scala, con controllo della formante. Stereo, con `mono` (ingresso sommato, uscita
identica sui due canali) e `bypass` (bypass dell'host, ritardato della latenza dichiarata) comuni a tutta la suite.
DSP originale basato su tecniche pubbliche.

## Parametri

| ID | Intervallo | Predefinito | Note |
|---|---|---|---|
| `mode` | Shift, Harmony | Shift | trasposizione / armonia |
| `quality` | Low latency, High quality | High quality | la latenza e' dichiarata: High quality = un frame STFT (2048 campioni a 44.1/48 kHz, 4096 a 88.2/96 kHz), Low latency = mezzo grano da 46 ms + 2 campioni |
| `formant` | bool | off | mantiene l'inviluppo spettrale (solo High quality) |
| `formantShift` | -12 .. +12 st | 0 | sposta l'inviluppo spettrale (solo High quality) |
| `semitones`, `cents` | -24 .. +24, -100 .. +100 | 0 | modo Shift; l'editor mostra l'intervallo musicale |
| `mix` | 0 .. 100 % | 100 | modo Shift, secco/effetto (il secco e' ritardato della latenza) |
| `direct`, `directLevel`, `directPan`, `directDelay` | bool, -60..+12 dB, -100..100 %, 0..500 ms | on, 0, 0, 0 | modo Harmony: segnale non trasposto (allineato in latenza) |
| `on1..6`, `level1..6`, `pan1..6`, `delay1..6` | bool, -60..+12 dB, -100..100 %, 0..500 ms | voci 1-2 attive, -3 dB | voci del modo armonia (alimentate con L+R) |
| `pitch1..6`, `cents1..6`, `formant1..6` | -24..+24 st, -100..100 ct, -12..+12 st | 4, 7, -5, 12, -12, 9 / 0 / 0 | `formant1..6` si somma a `formantShift` |
| `animation` | 0 .. 100 % | 0 | variazione casuale lenta di intonazione (fino a +-18 ct) e di tempo (0..12 ms) per voce |
| `link` | bool | off | tutte le voci usano il livello della voce 1 |
| `outGain` | -24 .. +12 dB | 0 | |
| `followScale` | bool | attivo (nuova istanza) | gli intervalli seguono la scala (nei due modi); default dichiarato spento, vedi sotto |
| `scaleKey`, `scaleType` | Do .. Si; Maggiore, Minore, Minore armonica, Minore melodica, Dorica, Frigia, Lidia, Misolidia, Locria, Pentatonica maggiore, Pentatonica minore, Blues | Do, Maggiore | attenuati con `followScale` spento |

## Comportamento

- High quality: vocoder di fase originale (STFT con finestra di Hann, passo = frame/4) con rilevamento dei picchi
  spettrali; la regione d'influenza di ogni picco viene traslata di `round(f*rapporto)-bin` e ruotata di una fase comune che
  avanza alla vera frequenza traslata (blocco di fase, i parziali restano coerenti). A 0 st esatti e senza elaborazione
  della formante i frame passano invariati. Formante: stima "true envelope" cepstrale (lifter = fs/450, due iterazioni di
  raffinamento), divisa prima della traslazione e riapplicata a `bin / rapportoFormante` (guadagno limitato a 0.03..30).
- Low latency: shifter granulare a due letture su linea di ritardo (grano 46 ms, finestre di Hann complementari).
  Ogni volta che una lettura riparte
  da capo viene posta, entro `fs/120` campioni piu' all'interno della linea di ritardo (mai piu' vicino alla testa di
  scrittura, quindi la latenza dichiarata non cambia), all'offset con la migliore correlazione normalizzata con l'uscita
  recente dell'altra lettura (96 punti, passo 2), cosi' le due letture restano in fase durante il crossfade. I test
  verificano la frequenza dominante entro +-1 % del bersaglio vero e +-5 cent a 220 e 880 Hz. I controlli di formante non
  agiscono: l'editor li disattiva (grigi) con Low latency.
- Cambiare `quality` o `mode` azzera gli shifter. La latenza dichiarata segue `quality` (aggiornata dal thread dei
  messaggi; se l'host automatizza `quality` dal thread audio, la nuova latenza arriva al successivo aggiornamento dell'editor).
- L'uscita e' ripulita (NaN/Inf a 0) e limitata a +-8.

## Test (44.1 e 96 kHz)

Segui la scala: terze di do maggiore su due ottave nei due modi e nelle due qualità (20 centesimi), aritmetica degli
intervalli in tutte le tonalità e scale, bending, ottave, centesimi, accordi e silenzio, tempi di cambio, stabilità su
note simili a corde, indipendenza dal blocco, CPU, stati vecchi e preset.

Controlli comuni (fuzz, stato, mono, bypass per entrambe le qualita', traduzioni, testo dei parametri, preset, editor) piu':
+12/-12 st su 440 Hz -> 880/220 Hz (+-1 %, entrambi i modi), trasposizione frazionaria, purezza spettrale (High quality >= 95 %
dell'energia entro +-2 % del bersaglio) e assenza di click (salto massimo tra campioni <= 1.5 picco 2 pi f / fs), picco
dell'inviluppo di un treno di impulsi filtrato entro +-15 % con conservazione della formante (e oltre 15 % senza), passaggio
esatto ritardato a 0 st, voci dell'armonizzatore.

## Segui la scala

- `semitones` e `pitch1..6` diventano il desiderio: suona l'intervallo verso la nota della scala più vicina a
  `nota suonata + desiderio` (a parità, quella più vicina alla nota suonata). Una nota suonata fuori scala vale come la
  nota della scala più vicina (la più bassa a parità) per scegliere il grado; il suo scostamento (bending, vibrato)
  resta, perché cambia solo l'intervallo. 0 e le ottave intere restano esatti. Centesimi, animazione e formanti si
  sommano sopra.
- La nota suonata viene da due rilevatori monofonici su S+D: una finestra di 22 ms che sente le note da 110 Hz in su, e
  una di 55 ms fino a 40 Hz, usata quando la prima non sente nulla, e una di 80 ms per ciò che sta più in basso (fino al
  si basso di un basso a cinque corde, 30,9 Hz), che lì ha l'ultima parola. Una nota vale se la chiarezza è almeno 0,95 e la sua fondamentale è presente (sotto 110 Hz basta 0,92 se la fondamentale ha -22 dB)
  (almeno -28 dB della potenza: altrimenti gli accordi con rapporti quasi semplici sembrano una nota bassa). Il cambio richiede più di 0,65 semitoni di distanza dalla nota attuale (le ottave non contano), due volte
  di seguito. Senza una nota chiara resta l'ultimo intervallo; dopo 0,5 s torna l'intervallo fisso impostato.
- Limiti, misurati su registrazioni pulite: le note singole di chitarra sono giuste per il 98 .. 100 % del tempo, ma
  circa 1 accordo su 10 (circa 1 su 30 con un altro esecutore) dà ancora una nota per più di un quinto della sua
  durata, per lo più una delle sue, e riceve l'intervallo di quella nota. Sul basso, con note che risuonano una
  sull'altra (let ring, armonici) resta la più forte; slide e bending sono seguiti mentre si muovono.
- L'intervallo scivola in 20 ms. I pannelli delle voci e la lettura di Trasposizione mostrano l'intervallo che suona.
- Non si aggiunge latenza. Il nuovo intervallo è deciso circa 20 .. 30 ms dopo una nuova nota dal do3 in su (60 .. 70 ms da
  mi1 a do2, 90 .. 100 ms sotto il mi1). In Alta qualità la latenza della STFT fa da anticipo: si sente 15 .. 30 ms dopo l'uscita della nota
  (50 ms sulle note più basse). In Bassa latenza il cambio segue la nota di almeno il tempo di decisione.
- Vecchie sessioni e preset utente non contengono `followScale`, quindi si caricano con lo switch spento; per lo stesso
  motivo il "valore di default" del parametro per l'host è spento, mentre una nuova istanza e il preset Default lo
  accendono. I preset di fabbrica diversi da Default e "Scale Harmony" lo tengono spento.

La scala vale in entrambi i modi, Trasposizione (la singola) e Armonia: non c'è un modo senza, quindi la riga della
scala non viene mai attenuata per il modo.
