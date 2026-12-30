<details open>
<summary><b>EN English</b></summary>

# Officina Lo-Fi (`Odeg`)

Lo-fi degradation. VST3 category Fx|Distortion, stereo, no latency. Per sample and channel the processed path is: `inGain` (-24...+24 dB) -> `saturation` (0-100 %, `tanh(g x) / tanh(g)` with g = 1 + 9 x amount) -> `lpPre` (4th-order low-pass, off at 20 kHz) -> sample-rate reduction -> bit-depth reduction -> `lpPost` (4th-order low-pass, off at 20 kHz).

**Sample rate** (`sampleRate`, 200 Hz...192 kHz, log): sample-and-hold decimation with a phase accumulator advancing `rate / fs` per sample; it is bypassed when the value is at or above the host rate. `aliasing` Raw keeps the aliases; Filtered first applies a 4th-order low-pass at 0.45 x rate. `jitter` (0-100 %) randomises the accumulator step by up to +/-80 % (the same random value for both channels). `linkResampler` makes the post low-pass follow the reduced rate (cut-off = min(`lpPost`, 0.45 x rate)).

**Bit depth** (`bitDepth`, 1-24, fractional allowed): mid-tread rounding of the clamped signal to M = max(1, 2^(bits-1) - 1) steps per side, so there are 2M + 1 levels (15 at 4 bit) and silence stays silent; at 24 bit (>= 23.99) the stage is bypassed. The signal is clamped to +/-1 before rounding.

`power` (0-100 %) scales the wet amount together with `mix` (wet fraction = mix x power); `outGain` -24...+12 dB. With bit depth 24, rate = host rate, saturation 0 and filters off, the output is an exact null against the input. Parameter ids are in `src/LoFiIds.h`; all plugins also have `mono` and host `bypass`.

Tests (`tests/`, 44.1 and 96 kHz): shared checks; null below -120 dB for the neutral settings; 4-bit output has at most 16 (and at least 10) distinct levels per channel; rate = fs/10 gives 90 % +/- 2 % equal consecutive samples; Filtered aliasing lowers a 9 kHz tone at 8 kHz rate by more than 20 dB (theory: about 32 dB); jitter changes the hold pattern; input gain +6 dB gives +6 dB; saturation stays within full scale; mix 0 and power 0 give the dry signal. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Lo-Fi (`Odeg`)

Degrado lo-fi. Categoria VST3 Fx|Distortion, stereo, senza latenza. Per campione e canale il percorso elaborato è: `inGain` (da -24 a +24 dB) -> `saturation` (0-100 %, `tanh(g x) / tanh(g)` con g = 1 + 9 x quantità) -> `lpPre` (passa-basso del 4° ordine, spento a 20 kHz) -> riduzione della frequenza di campionamento -> riduzione della profondità in bit -> `lpPost` (passa-basso del 4° ordine, spento a 20 kHz).

**Frequenza di campionamento** (`sampleRate`, da 200 Hz a 192 kHz, logaritmica): decimazione sample-and-hold con un accumulatore di fase che avanza di `rate / fs` per campione; è esclusa quando il valore è pari o superiore alla frequenza dell'host. `aliasing` Raw lascia gli alias; Filtered applica prima un passa-basso del 4° ordine a 0,45 x frequenza. `jitter` (0-100 %) rende casuale il passo dell'accumulatore fino a +/-80 % (lo stesso valore casuale per i due canali). `linkResampler` fa seguire al passa-basso finale la frequenza ridotta (taglio = min(`lpPost`, 0,45 x frequenza)).

**Profondità in bit** (`bitDepth`, 1-24, valori frazionari ammessi): arrotondamento mid-tread del segnale limitato a M = max(1, 2^(bit-1) - 1) passi per lato, quindi 2M + 1 livelli (15 a 4 bit) e il silenzio resta silenzio; a 24 bit (>= 23,99) lo stadio è escluso. Il segnale è limitato a +/-1 prima dell'arrotondamento.

`power` (0-100 %) scala la quantità wet insieme a `mix` (frazione wet = mix x power); `outGain` da -24 a +12 dB. Con 24 bit, frequenza pari a quella dell'host, saturazione 0 e filtri spenti l'uscita è un null esatto rispetto all'ingresso. Gli id dei parametri sono in `src/LoFiIds.h`; tutti i plugin hanno anche `mono` e `bypass` dell'host.

Test (`tests/`, 44,1 e 96 kHz): controlli condivisi; null sotto -120 dB con le impostazioni neutre; l'uscita a 4 bit ha al massimo 16 (e almeno 10) livelli distinti per canale; frequenza = fs/10 dà il 90 % +/- 2 % di campioni consecutivi uguali; l'aliasing Filtered abbassa di oltre 20 dB un tono a 9 kHz con frequenza 8 kHz (teoria: circa 32 dB); il jitter cambia lo schema di hold; guadagno in ingresso +6 dB dà +6 dB; la saturazione resta entro il fondoscala; mix 0 e power 0 danno il segnale dry. Testi della GUI in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
