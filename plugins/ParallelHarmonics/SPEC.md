<details open>
<summary><b>EN English</b></summary>

# Officina Parallel Harmonics (`Ohar`)

Two parallel harmonic generators, **High** (for the highs) and **Low** (for the lows). VST3 category Fx|Other, stereo. The generators run at 2x oversampling (IIR half-band); the dry signal goes through a plain delay equal to the reported latency and the generated harmonics are added to it, so `mix` 0 is an exact null.

Per generator: a **4-band pre-EQ** (`edgeBn*` / `bodyBn*`, n = 1-4: type Off / Peak / Low shelf / High shelf / Low-pass / High-pass, frequency 20 Hz-20 kHz, gain +-18 dB for Peak and shelves, Q 0.3-10; RBJ biquads) selects what feeds the generator; `eqBypass` feeds both with the full-range input. `send` (0-36 dB) is the drive of a tanh stage u = tanh(g x). `harmonicsMode` combines powers of u: Even = u^2 (even harmonics only), Odd = u^3 (odd only), Balanced = 0.7 u^2 + 0.7 u^3, Full = 0.5 u^2 + 0.5 u^3 + 0.35 u^4 + 0.35 u^5. The result is DC-blocked (20 Hz) and scaled by `return` (-inf...+12 dB). Edge and Body are summed.

**Tape** (`tapeSpeed`: Off / Low / Medium / High; `tapeDepth` 0-100 %): applied to the summed generated signal only. A light amplitude modulation (+-5 % x depth, wow 0.8 / 0.5 / 0.3 Hz plus flutter 5 / 7 / 9 Hz), a saturation tanh(k y)/k with k = 1 + 2 x depth and a 2nd-order low-pass (8 / 14 / 19 kHz).

`mix` (0-100 %) scales the generated signal added to the dry; `outGain` (-24...+12 dB) is the final gain. Output is limited to +-16 and always finite.

Parameter ids are in `src/ParallelHarmonicsIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz: shared checks plus null at mix 0 (tape off and on), Even mode 2nd harmonic >= 3rd + 30 dB, Odd mode the opposite (1 kHz sine), pre-EQ gating of the generator, tape stage bounded. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Parallel Harmonics (`Ohar`)

Due generatori armonici in parallelo, **High** (per gli alti) e **Low** (per i bassi). Categoria VST3 Fx|Other, stereo. I generatori girano con oversampling 2x (half-band IIR); il segnale dry passa da un semplice ritardo pari alla latenza dichiarata e le armoniche generate gli sono sommate: `mix` 0 è un null esatto.

Per generatore: un **pre-EQ a 4 bande** (`edgeBn*` / `bodyBn*`, n = 1-4: tipo Off / Peak / Low shelf / High shelf / Low-pass / High-pass, frequenza 20 Hz-20 kHz, guadagno +-18 dB per Peak e shelf, Q 0,3-10; biquad RBJ) sceglie ciò che alimenta il generatore; `eqBypass` alimenta entrambi con l'ingresso a banda piena. `send` (0-36 dB) è il drive di uno stadio tanh u = tanh(g x). `harmonicsMode` combina potenze di u: Even = u^2 (solo armoniche pari), Odd = u^3 (solo dispari), Balanced = 0,7 u^2 + 0,7 u^3, Full = 0,5 u^2 + 0,5 u^3 + 0,35 u^4 + 0,35 u^5. Il risultato è privato della continua (20 Hz) e scalato da `return` (-inf...+12 dB). Edge e Body sono sommati.

**Nastro** (`tapeSpeed`: Off / Low / Medium / High; `tapeDepth` 0-100 %): applicato solo al segnale generato sommato. Una leggera modulazione d'ampiezza (+-5 % x profondità, wow 0,8 / 0,5 / 0,3 Hz più flutter 5 / 7 / 9 Hz), una saturazione tanh(k y)/k con k = 1 + 2 x profondità e un passa-basso del 2° ordine (8 / 14 / 19 kHz).

`mix` (0-100 %) scala il segnale generato sommato al dry; `outGain` (-24...+12 dB) è il guadagno finale. L'uscita è limitata a +-16 e sempre finita.

Gli id dei parametri sono in `src/ParallelHarmonicsIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz: controlli condivisi più null a mix 0 (nastro spento e acceso), modo Even con 2a armonica >= 3a + 30 dB, modo Odd il contrario (seno a 1 kHz), selezione del generatore da parte del pre-EQ, stadio nastro limitato. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
