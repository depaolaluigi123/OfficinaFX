[English](SPEC.md) | **Italiano**

# Officina Sound Generator (`Ogen`)

Generatore di segnali di prova per controllare livelli, diffusori, ambienti e catene: toni, tre rumori, uno sweep, impulsi e un segnale a due toni. La sicurezza viene prima: il generatore parte sempre spento, anche quando si carica una sessione salvata con il generatore acceso, e i preset non lo accendono mai. Accanto al pulsante di accensione c'e' l'avviso "Abbassa prima il volume".

## Parametri

Id in `src/SoundGeneratorIds.h`. Valori predefiniti tra parentesi.

- `on` [spento]. Mai ripristinato come acceso (vedi Sicurezza). Non cambiato dai preset.
- `signal`: Sine / Square / Triangle / Saw / White Noise / Pink Noise / Brown Noise / Sweep / Impulses / Two Tones [Sine].
- `frequency` 10..20000 Hz, logaritmico [1000]; `frequency2` 10..20000 Hz [7000] (Due toni, secondo tono).
- `level` -60..0 dBFS [-20].
- `channels`: Both / Left / Right / Opposite [Both]. Opposite: il canale destro e' il sinistro invertito (in italiano "Fase opposta").
- `sweepStart` [20 Hz], `sweepEnd` [20 kHz] (10..20000 Hz), `sweepTime` 0,5..60 s [10], `sweepLoop` [spento].
- `impulseRate` 0,5..20 Hz [2].
- `addInput` [spento]: spento = il generatore sostituisce l'ingresso mentre e' acceso; acceso = si somma all'ingresso.
- Piu' `mono` e il `bypass` dell'host. Indicatori (non parametri): ingresso S/D, uscita S/D.
- L'interfaccia mostra solo i controlli del segnale scelto: frequenza (toni singoli), frequenza 1 e 2 (Due toni), inizio / fine / durata / ripeti (Sweep), cadenza (Impulsi), nulla per i rumori.

## Comportamento

- `on` spento: l'ingresso passa identico bit per bit (solo NaN/Inf diventano 0 e i valori oltre +-32 sono limitati). Con `mono` acceso l'ingresso e' mediato e copiato, come in ogni plugin della suite.
- `on` acceso: il generatore parte dall'inizio (fase 0, inizio dello sweep, primo impulso) ed entra in dissolvenza in 20 ms mentre l'ingresso esce in 20 ms (o resta, con `addInput`). Lo spegnimento fa il contrario. Cambiando `signal` durante il funzionamento il vecchio segnale esce in 10 ms, si cambia e il nuovo entra in 10 ms. Livello, frequenza, canali e `addInput` cambiano con rampe di 20 ms. Spegnere e riaccendere durante la dissolvenza riavvia il segnale senza scatti.
- `mono` acceso: il generatore va a entrambe le uscite qualunque sia `channels` (in un risultato mono il canale destro non puo' essere diverso).
- Sweep con `sweepLoop` spento: un solo passaggio, poi silenzio; `on` resta acceso. Spegnere e riaccendere (o scegliere di nuovo Sweep) per ripetere. Con il loop riparte subito alla fine.
- Il bypass e' quello della suite: ingresso diretto, nessuna latenza.

## Sicurezza

`setStateInformation` azzera `on` dentro i dati caricati prima di applicare qualsiasi cosa, quindi nemmeno un blocco puo' girare con il generatore acceso, e poi forza il parametro a 0. I preset di fabbrica e utente escludono `on`. Il valore `on` = 1 viene comunque scritto quando si salva lo stato (l'host vede lo stato vero), semplicemente non viene mai ripristinato. Limite di uscita +-32.

## DSP

Latenza 0. Stato in double.

- **Livello.** Sinusoide, quadra, triangolare, dente di sega: il picco dell'onda ideale e' `level`. Rumori: l'RMS e' quello di una sinusoide di quel livello (`level - 3,01 dB`), campioni limitati a +-1 (0 dBFS); un rumore bianco a 0 dBFS e' quindi tagliato su circa il 14 % dei campioni. Due toni: 0,8 del picco a f1 piu' 0,2 a f2 (4:1, 12,04 dB), la somma non supera mai il picco. Impulsi: campioni singoli (positivi) di valore `level`, alla cadenza `impulseRate`, il primo all'avvio.
- **Sinusoide / Due toni.** Accumulatori di fase in double (cicli), `std::sin`. Le frequenze sono smussate in modo geometrico in 20 ms; a regime la frequenza e' esatta.
- **Quadra, triangolare, dente di sega.** Tabelle d'onda a banda limitata costruite in `prepare`, una per terzo d'ottava da 10 Hz (34 tabelle). Una tabella serve le fondamentali fino alla sua frequenza massima e contiene le armoniche dell'onda ideale sotto `min (20 kHz, 0,49 fs)` a quella frequenza; la dimensione e' la potenza di due successiva a 8 volte le armoniche (almeno 2048), fino a 16384 punti. Costruite con una FFT inversa, con le ampiezze delle onde ideali (sega `2/(pi h)`, quadra `4/(pi h)` per h dispari, triangolare `8/(pi^2 h^2)` per h dispari), uguali per ogni tabella. Interpolazione di Hermite a 4 punti. Quando una frequenza in glissando supera il confine tra due tabelle, le due tabelle sono sfumate in 5 ms (in salita si cambia al confine, in discesa 0,15 passi di tabella sotto). Il sovraccarico di Gibbs della serie troncata resta: a basse frequenze la sega supera `level` di circa 0,7 dB e la quadra di circa 1,4 dB, il triangolare no. Alle frequenze alte un'onda ha poche armoniche, quindi picco e RMS sono sotto l'ideale (a 7 kHz il triangolare e' una sinusoide pura di ampiezza 8/pi^2).
- **Bianco.** Gaussiano (Box-Muller su un generatore PCG32). **Rosa.** Bianco attraverso una somma di 22-26 filtri passa-basso a un polo, due per ottava da 10 Hz a 0,4 fs; i guadagni sono calcolati in `prepare` per la frequenza di campionamento reale (minimi quadrati iterati sulla fase della risposta) in modo che il modulo segua `1/sqrt (f)` entro 0,07 dB da 30 Hz a 15 kHz, e normalizzati analiticamente a varianza unitaria. **Marrone.** Bianco attraverso un passa-basso a un polo a 6 Hz (-6,02 dB/ottava sopra, entro 0,2 dB/ottava da 20 Hz), varianza unitaria. I tre generatori sono indipendenti (semi propri, fissi di default, `setNoiseSeed` li cambia); lo stesso rumore va a entrambi i canali.
- **Sweep.** Esponenziale, `f (p) = start * (end/start)^p`; la fase e' l'integrale esatto per campione, quindi coincide con `start T / ln (end/start) (k^(t/T) - 1)` alla precisione del double. Dissolvenze a coseno rialzato di 10 ms all'inizio e alla fine. Con inizio maggiore della fine lo sweep scende. A meta' tempo passa per `sqrt (start end)` (632 Hz per 20 Hz..20 kHz). Cambiare i parametri dello sweep durante il funzionamento mantiene la fase continua.
- **Canali.** Guadagni sinistro/destro: Both 1/1, Left 1/0, Right 0/1, Opposite 1/-1 (S + D = 0 esatto), rampe di 20 ms.
- **Robustezza.** L'ingresso non finito diventa 0; uno stato non finito del generatore lo azzera e da' silenzio per quel campione.

## Latenza

0 campioni.

## Interfaccia

Dimensione base 620 x 360, colore ambra. Pannello sinistro GENERATORE: grande pulsante rotondo di accensione (scuro da spento, rosso con alone quando funziona) e l'avviso. Pannello centrale SEGNALE: dieci pulsanti con il disegno di ogni forma d'onda e i controlli del segnale scelto. Pannello destro USCITA: manopola del livello, scelta dei canali, indicatori IN e OUT, interruttore "Somma ingresso". Testi in inglese e italiano.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/soundgenerator_tests.cpp`), i valori sono stampati: parte spento e passa identico (anche dopo accensione/spegnimento); uno stato salvato con `on` = 1 si carica con `on` = 0 (anche durante il funzionamento) e da' silenzio; i preset non accendono e non toccano `on`; RMS della sinusoide entro 0,05 dB a -60, -20 e 0 dB e quattro frequenze, picco a 997 Hz, frequenza entro 0,01 % per tutti i toni, sinusoide contro la sinusoide ideale (errore 4e-9); RMS e picco di quadra/triangolare/sega a 100 Hz; contenuto non armonico (aliasing) di sega, quadra e triangolare a 997, 3007, 7001, 60 e 15000 Hz sotto -80 dB (misurato -90 dB e meno); dimensioni, limiti di banda, contenuto e picchi delle tabelle; livelli e 4:1 dei due toni; gli impulsi sono campioni singoli del livello alla cadenza giusta; RMS di bianco, rosa e marrone entro 0,3 dB su 10 s; spettri di Welch su 100 s: bianco piatto, rosa -3 dB/ottava, marrone -6 dB/ottava entro 0,3 dB, ogni banda d'ottava entro 0,3 dB dalla retta; risposta del filtro rosa entro 0,3 dB e varianza unitaria; sweep contro la fase esatta (4e-9), frequenza a meta' tempo, silenzio dopo un passaggio, riavvio, loop, dissolvenze; Left/Right/Opposite (S + D == 0 esatto); ingresso sostituito / sommato; nessuno scatto su accensione/spegnimento, segnale, canali, frequenza e livello (con e senza ingresso); indipendenza dalla dimensione del blocco (identica bit per bit) per tutti e dieci i segnali; ingresso NaN/Inf; fuzz, mono (anche con il generatore acceso), bypass, latenza, traduzioni, testo dei parametri, preset, disegno dell'editor (e dell'editor con altri segnali scelti).

## Limiti noti

- L'RMS del rumore marrone su 10 s varia di circa +-0,5 dB tra le realizzazioni (la potenza sta a pochi Hz, dove una finestra di 10 s contiene pochi valori indipendenti); il test usa semi fissi e passa (0,03 e 0,29 dB di scarto a 44,1 e 96 kHz), ma 0,3 dB non e' garantito per altri semi.
- Quadra e sega superano `level` per il sovraccarico di Gibbs; ai livelli piu' alti possono superare 0 dBFS fino a 1,4 dB.
- Sopra circa 2 kHz le onde a banda limitata hanno poche armoniche e il loro livello e' sotto l'ideale.
- I campioni dei rumori sono tagliati a 0 dBFS, il che abbassa l'RMS del rumore bianco forte (`level` sopra circa -8 dB).
- Con `mono` acceso la scelta `channels` non ha effetto.
- Il rosa sotto 20 Hz e il marrone sotto circa 6 Hz sono piatti, non estesi; 10 Hz e' l'angolo piu' basso.
