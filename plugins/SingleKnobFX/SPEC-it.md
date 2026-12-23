[English](SPEC.md) | **Italiano**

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
