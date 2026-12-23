[English](SPEC.md) | **Italiano**

# Officina Impulse Response Loader - specifica

Riverbero a convoluzione a latenza zero (stereo, bypass dell'host, interruttore `mono`). Due slot di risposta all'impulso (A / B) uniti da un crossfade. Non sono incluse risposte di terze parti: le sorgenti integrate sono generate nel codice.

## Motore
- Convoluzione partizionata non uniforme (FFT propria): forma diretta per i campioni 0..127, poi tre livelli di partizioni uniformi (64, 512, 4096) con il lavoro distribuito su ogni blocco. Latenza: 0 campioni.
- I motori sono costruiti in un thread di sfondo e sostituiti in modo atomico; il thread audio non alloca, non usa lock e non legge file. Il cambio fa un crossfade di 30 ms (il primo set e' applicato subito). Le risposte sono limitate a 524288 campioni (le piu' lunghe sono tagliate con dissolvenza).
- Sorgenti per slot: Nessuna, File (wav, aiff, flac, ogg; 1, 2 o 4 canali), Stanza piccola, Sala grande, Piastra (stereo), Cassa 1x12 / 4x12 / 2x10 (mono; rumore filtrato, risonanze e riflessioni). I file mancanti o illeggibili sono segnalati nell'editor e trattati come silenzio.
- I percorsi dei file sono salvati nello stato (proprieta' `slotAPath`, `slotBPath`).

## Parametri
Come nella versione inglese. Differenze dalle note di progetto: gli slot si scelgono con `sourceA` / `sourceB` (scelta che include "File") invece di `slotA` / `slotB`; `irLength` parte da 1 %, non da 0 %.
L'uscita passa da un limitatore di sicurezza trasparente (lineare fino a +24 dBFS, asintoto +30 dBFS) per mantenere limitate le impostazioni estreme.

## Test (44,1 e 96 kHz)
Impulso identita' = nullo (< -120 dB); eco esatto a 2 campioni; uguale alla convoluzione diretta (< -110 dB); il caricamento non blocca mai l'audio; A/B al 50 % = media (< -100 dB); IR generate; stretch/lunghezza; stato con file e file mancante; ritardo/fase; piu' i controlli condivisi.
