[English](SPEC.md) | **Italiano**

# Officina Transient Shaper (`Otrn`)

Shaper di transienti indipendente dal livello (attacco e sustain), a banda larga o a 4 bande. Parametri, id e codici sono identici alla sezione inglese (`SPEC.md`).

I parametri sono elencati nella sezione inglese; tutti i testi dell'interfaccia sono disponibili in inglese e in italiano.

## Note di implementazione

- Rilevamento indipendente dal livello: un inviluppo di picco con hold e confrontato con un inseguitore veloce (0,2 ms) e inseguitori lenti (`attackDuration`, `sustainDuration`); i guadagni derivano dalla differenza in dB tra loro con una zona morta stabilita dalla sensibilita. La forma (Sharp / Medium / Soft) sceglie la curva di risposta e lo smorzamento del guadagno.
- Attack agisce dove l'inseguitore veloce supera quello lento (attacchi); Sustain agisce sui decadimenti piu rapidi di `sustainDuration`.
- Le quantita sono scalate a un massimo di +/-24 dB. In modo Multiband il segnale e diviso in 4 bande (Linkwitz-Riley), le quantita di banda si sommano a quelle globali di Attack/Sustain, ogni banda si puo disattivare.
- Listen emette la differenza tra segnale elaborato e originale per la componente scelta.
- Protezione uscita: Off, Soft clip (oltre 0,9) o Limiter (limitatore ad attacco istantaneo con rilascio). Latenza zero.

Licenza: GPLv3. Tutto il codice e originale ed e scritto a partire da tecniche pubbliche.
