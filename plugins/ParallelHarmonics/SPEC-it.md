[English](SPEC.md) | **Italiano**

# Officina Parallel Harmonics (`Ohar`)

Due generatori armonici in parallelo, **High** (per gli alti) e **Low** (per i bassi). Categoria VST3 Fx|Other, stereo. I generatori girano con oversampling 2x (half-band IIR); il segnale dry passa da un semplice ritardo pari alla latenza dichiarata e le armoniche generate gli sono sommate: `mix` 0 è un null esatto.

Per generatore: un **pre-EQ a 4 bande** (`edgeBn*` / `bodyBn*`, n = 1-4: tipo Off / Peak / Low shelf / High shelf / Low-pass / High-pass, frequenza 20 Hz-20 kHz, guadagno +-18 dB per Peak e shelf, Q 0,3-10; biquad RBJ) sceglie ciò che alimenta il generatore; `eqBypass` alimenta entrambi con l'ingresso a banda piena. `send` (0-36 dB) è il drive di uno stadio tanh u = tanh(g x). `harmonicsMode` combina potenze di u: Even = u^2 (solo armoniche pari), Odd = u^3 (solo dispari), Balanced = 0,7 u^2 + 0,7 u^3, Full = 0,5 u^2 + 0,5 u^3 + 0,35 u^4 + 0,35 u^5. Il risultato è privato della continua (20 Hz) e scalato da `return` (-inf...+12 dB). Edge e Body sono sommati.

**Nastro** (`tapeSpeed`: Off / Low / Medium / High; `tapeDepth` 0-100 %): applicato solo al segnale generato sommato. Una leggera modulazione d'ampiezza (+-5 % x profondità, wow 0,8 / 0,5 / 0,3 Hz più flutter 5 / 7 / 9 Hz), una saturazione tanh(k y)/k con k = 1 + 2 x profondità e un passa-basso del 2° ordine (8 / 14 / 19 kHz).

`mix` (0-100 %) scala il segnale generato sommato al dry; `outGain` (-24...+12 dB) è il guadagno finale. L'uscita è limitata a +-16 e sempre finita.

Gli id dei parametri sono in `src/ParallelHarmonicsIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz: controlli condivisi più null a mix 0 (nastro spento e acceso), modo Even con 2a armonica >= 3a + 30 dB, modo Odd il contrario (seno a 1 kHz), selezione del generatore da parte del pre-EQ, stadio nastro limitato. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.
