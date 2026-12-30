<details open>
<summary><b>EN English</b></summary>

# Officina Single Knob FX (`Osfx`)

Eight single-control processors in one plugin. VST3 category Fx|Other, stereo, no latency. `type` selects the processor; `knob` (0-10, default 0) is the single main control, drawn big in the GUI, plus at most two small controls that are shown only for the types that use them. At `knob` 0 every type is transparent (null below -80 dB); Filter Sweep, whose knob is bipolar, is transparent at its centre (`knob` 5). The knob is smoothed (20 ms); on a type change the state is reset and the knob jumps to its value. Coefficients are refreshed every 16 samples. Everything is original code from public techniques, written for this plugin (the compressor and limiter are compact engines of the same family as Smooth Compressor and Limiter, not shared code).

| type | what the knob does | extras |
|---|---|---|
| Bright | high shelf at 5 kHz (+0.6 dB per step), 3 kHz presence bell (+0.3 dB per step) and a gentle harmonic excitation of content above 4 kHz | - |
| Saturation | tube-like saturation: `tanh(g x + 0.15)` with g = 1 + 0.8 x knob, DC-blocked, blended in by knob/10, with a tone tilt (+0.2 dB per step at 300 Hz, -0.2 dB at 3 kHz) | - |
| Sweep | knob 0 = 4th-order low-pass at 80 Hz, 5 = off, 10 = 4th-order high-pass at 8 kHz (exponential sweep, crossfaded in over the first 4 % around the centre) | `resonance` (Q 0.7-7.7) |
| Limiter | input gain +1.2 dB per step (up to +12 dB) into a stereo-linked peak limiter (0.3 ms attack, 80 ms release) with a hard 0.966 (-0.3 dB) ceiling | - |
| Weight | low shelf at 100 Hz (+0.8 dB per step), harmonics of the content below 120 Hz and an octave-down flip-flop sub-harmonic (low-passed at 80 Hz) | - |
| Squeeze | compressor with an automatic threshold (3 s average of the input level minus 4 dB), ratio 1:1-6:1, 15 ms attack / 120 ms release on the gain reduction in dB, make-up +0.35 dB per step | `input` (-12...+12 dB) |
| Pump | tempo-synced ducking, gain `1 - 0.95 x knob/10 x (1 - phase)^3` per cycle, 1 ms smoothing; follows the host position when playing, otherwise free-runs at the host tempo (120 bpm when unknown) | `offset` (0-100 % of the cycle), `rate` (1/4, 1/8, 1/2, 1 bar) |
| Space | 8-line feedback delay network (Householder matrix, 30-73 ms lines at 44.1 kHz, RT60 1.1 s, damped), wet amount up to 1.4 x knob/10, dry reduced by up to 25 % | - |

Parameter ids are in `src/SingleKnobFXIds.h`; all plugins also have `mono` and host `bypass`. Tests (`tests/`, 44.1 and 96 kHz): shared checks; knob 0 null below -80 dB for every type (Sweep at its centre); Bright +4 dB at 10 kHz and flat at 200 Hz; Saturate third harmonic above -40 dB; Sweep attenuation more than 40 dB at both ends; Loud +12 dB gain and output never above 0.9661; Weight above +4 dB at 60 Hz; Squeeze shrinks a 20 dB level step to below 17 dB; Pump dip/recovery of more than 15 dB at every cycle start for all four rates with a mock transport at 120 bpm (periods 0.5, 0.25, 1 and 2 s); Space tail above -60 dB (none at knob 0). GUI texts are English/Italian. Licence: GPLv3.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Single Knob FX (`Osfx`)

Otto processori a controllo singolo in un solo plugin. Categoria VST3 Fx|Other, stereo, senza latenza. `type` sceglie il processore; `knob` (0-10, predefinito 0) è il controllo principale, grande nella GUI, più al massimo due controlli piccoli mostrati solo per i tipi che li usano. Con `knob` 0 ogni tipo è trasparente (null sotto -80 dB); Sweep, la cui manopola è bipolare, è trasparente al centro (`knob` 5). La manopola è smussata (20 ms); al cambio di tipo lo stato viene azzerato e la manopola salta al suo valore. I coefficienti sono aggiornati ogni 16 campioni. Tutto è codice originale da tecniche pubbliche, scritto per questo plugin (compressore e limiter sono motori compatti della stessa famiglia di Smooth Compressor e Limiter, non codice condiviso).

| type | cosa fa la manopola | extra |
|---|---|---|
| Bright | shelf alto a 5 kHz (+0,6 dB per passo), campana di presenza a 3 kHz (+0,3 dB per passo) e leggera eccitazione armonica sopra 4 kHz | - |
| Saturation | saturazione tipo valvola: `tanh(g x + 0,15)` con g = 1 + 0,8 x knob, senza continua, miscelata con knob/10, con inclinazione tonale (+0,2 dB per passo a 300 Hz, -0,2 dB a 3 kHz) | - |
| Sweep | knob 0 = passa-basso del 4° ordine a 80 Hz, 5 = spento, 10 = passa-alto del 4° ordine a 8 kHz (sweep esponenziale, inserito in dissolvenza nel primo 4 % attorno al centro) | `resonance` (Q 0,7-7,7) |
| Limiter | guadagno in ingresso +1,2 dB per passo (fino a +12 dB) in un limiter di picco collegato (attacco 0,3 ms, rilascio 80 ms) con soffitto rigido a 0,966 (-0,3 dB) | - |
| Weight | shelf basso a 100 Hz (+0,8 dB per passo), armoniche dei contenuti sotto 120 Hz e sub-armonica un'ottava sotto con flip-flop (passa-basso a 80 Hz) | - |
| Squeeze | compressore con soglia automatica (media su 3 s del livello in ingresso meno 4 dB), rapporto da 1:1 a 6:1, attacco 15 ms / rilascio 120 ms sulla riduzione in dB, make-up +0,35 dB per passo | `input` (da -12 a +12 dB) |
| Pump | ducking sincronizzato al tempo, guadagno `1 - 0,95 x knob/10 x (1 - fase)^3` per ciclo, smussato a 1 ms; segue la posizione dell'host in riproduzione, altrimenti scorre libero al tempo dell'host (120 bpm se ignoto) | `offset` (0-100 % del ciclo), `rate` (1/4, 1/8, 1/2, 1 battuta) |
| Space | rete di ritardi con feedback a 8 linee (matrice di Householder, linee da 30 a 73 ms a 44,1 kHz, RT60 1,1 s, smorzate), quantità wet fino a 1,4 x knob/10, dry ridotto fino al 25 % | - |

Gli id dei parametri sono in `src/SingleKnobFXIds.h`; tutti i plugin hanno anche `mono` e `bypass` dell'host. Test (`tests/`, 44,1 e 96 kHz): controlli condivisi; null di knob 0 sotto -80 dB per ogni tipo (Sweep al centro); Bright +4 dB a 10 kHz e piatto a 200 Hz; Saturate con terza armonica sopra -40 dB; Sweep con attenuazione oltre 40 dB a entrambi gli estremi; Loud con +12 dB e uscita mai sopra 0,9661; Weight oltre +4 dB a 60 Hz; Squeeze riduce un salto di 20 dB a meno di 17 dB; Pump con caduta/recupero oltre 15 dB a ogni inizio ciclo per tutte e quattro le divisioni con trasporto simulato a 120 bpm (periodi 0,5, 0,25, 1 e 2 s); coda di Space sopra -60 dB (assente con knob 0). Testi della GUI in inglese/italiano. Licenza: GPLv3.

</details>
