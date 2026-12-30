<details open>
<summary><b>EN English</b></summary>

# Officina Exciter (`Oexc`)

Harmonic brightener with two types, selected by `type`. VST3 category Fx|Other, stereo. The harmonic generators run at 2x oversampling (IIR half-band); the dry signal goes through a plain delay equal to the reported latency, and everything generated is added to it, so the plugin is an exact null whenever nothing is generated.

**Classic.** `tune` (1-10 kHz) sets a 4th-order high-pass on the side-chain; its output goes through a saturator whose input gain is `drive` (0-30 dB) times (1 + 3 x `harmonics`) and whose output is scaled by 1/sqrt(gain). `mode` A is an odd-symmetric tanh (odd harmonics); mode B is a full-wave rectifier |t| (even harmonics only). The result goes through a second 4th-order high-pass at `tune` (so only content above `tune` is added), may receive white noise (`noise`, up to -30 dBFS) and is scaled by `mix` (0-100 %) and added to the dry signal. `mix` 0 is an exact null. `direct` and `punch` do not act in this type.

**Multiband.** Five Linkwitz-Riley 4th-order bands split at 150, 600, 2500 and 8000 Hz (fixed). Per band, `bandDrive1..5` (0-100 %) adds the enhancement `x - tanh(2.5 x)/2.5` (odd harmonics, level dependent, 2x oversampled) and `bandWidth1..5` (0-200 %) scales the band's side signal (added as (width - 1) x side). `direct` (-inf...+6 dB) is the dry level and `punch` (0-100 %) boosts the dry transients (fast 1 ms envelope above slow 40 ms envelope, limited to +200 % at 100 %). The dry signal is the sum of the five bands (an allpass: flat magnitude, phase shifted around the crossovers), so with all drives 0, widths 100 %, punch 0 and direct 0 dB the magnitude response is flat. `mono` removes the side signal.

`outGain` (-24...+12 dB) applies to both types. Parameter ids are in `src/ExciterIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz: shared checks plus single-band null (mix 0), harmonics added above `tune` only (2 kHz tone, tune 5 kHz: 6 kHz added > -50 dBFS, added 2 kHz at least 8.7 dB below it: theory 10.7 dB from the odd-harmonic series of tanh and the two 4th-order high-passes, minus 2 dB margin), even mode favouring the 2nd harmonic, multiband flat magnitude (0.1 dB), band-drive third harmonic, width 0 removing a side signal by >= 12 dB. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Exciter (`Oexc`)

Eccitatore armonico con due tipi, scelti da `type`. Categoria VST3 Fx|Other, stereo. I generatori armonici girano con oversampling 2x (half-band IIR); il segnale dry passa da un semplice ritardo pari alla latenza dichiarata e tutto ciò che viene generato gli è sommato: il plugin è un null esatto quando non si genera nulla.

**Classic.** `tune` (1-10 kHz) imposta un passa-alto del 4° ordine sul side-chain; l'uscita passa in un saturatore il cui guadagno d'ingresso è `drive` (0-30 dB) per (1 + 3 x `harmonics`) e la cui uscita è scalata per 1/sqrt(guadagno). Il modo A è una tanh a simmetria dispari (armoniche dispari); il modo B è un raddrizzatore a onda intera |t| (solo armoniche pari). Il risultato passa in un secondo passa-alto del 4° ordine a `tune` (si aggiunge solo contenuto sopra `tune`), può ricevere rumore bianco (`noise`, fino a -30 dBFS), è scalato da `mix` (0-100 %) e sommato al dry. `mix` 0 è un null esatto. `direct` e `punch` non agiscono in questo tipo.

**Multiband.** Cinque bande Linkwitz-Riley del 4° ordine, divise a 150, 600, 2500 e 8000 Hz (fisse). Per banda, `bandDrive1..5` (0-100 %) aggiunge il potenziamento `x - tanh(2,5 x)/2,5` (armoniche dispari, dipendente dal livello, oversampling 2x) e `bandWidth1..5` (0-200 %) scala il segnale laterale della banda (aggiunto come (ampiezza - 1) x laterale). `direct` (-inf...+6 dB) è il livello dry e `punch` (0-100 %) enfatizza i transienti del dry (inviluppo veloce di 1 ms sopra quello lento di 40 ms, limitato a +200 % al 100 %). Il segnale dry è la somma delle cinque bande (un passa-tutto: modulo piatto, fase ruotata attorno ai crossover), perciò con drive a 0, ampiezze al 100 %, punch 0 e direct 0 dB la risposta in modulo è piatta. `mono` elimina il segnale laterale.

`outGain` (-24...+12 dB) vale per entrambi i tipi. Gli id dei parametri sono in `src/ExciterIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz: controlli condivisi più null single-band (mix 0), armoniche aggiunte solo sopra `tune` (seno a 2 kHz, tune 5 kHz: 6 kHz aggiunto > -50 dBFS, 2 kHz aggiunto almeno 8,7 dB sotto: teoria 10,7 dB dalla serie di armoniche dispari della tanh e dai due passa-alto del 4° ordine, meno 2 dB di margine), modo pari che favorisce la 2a armonica, modulo piatto multiband (0,1 dB), terza armonica del drive di banda, ampiezza 0 che rimuove un segnale laterale di >= 12 dB. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
