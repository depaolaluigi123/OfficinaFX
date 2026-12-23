[English](SPEC.md) | **Italiano**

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
