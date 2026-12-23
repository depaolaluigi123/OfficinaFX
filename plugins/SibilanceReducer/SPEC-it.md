[English](SPEC.md) | **Italiano**

# Officina Sibilance Reducer (`Odes`)

Riduttore di sibilanti con rilevamento a banda, modalita Split / Wide, soglia automatica e ascolto del segnale rilevato o rimosso. Parametri, id e codici sono identici alla sezione inglese (`SPEC.md`).

I parametri sono elencati nella sezione inglese; tutti i testi dell'interfaccia sono disponibili in inglese e in italiano.

## Note di implementazione

- Banda di rilevamento: filtri a variabile di stato passa-alto e passa-basso attorno a `frequency`; rilevatori di picco con collegamento stereo.
- `autoThreshold` rende la soglia relativa: il livello della banda rilevata e confrontato con il livello a banda larga (pavimento a -70 dB), cosi la riduzione segue il rapporto sibilanti/corpo.
- Calcolo del guadagno: soft knee di 4 dB, `range` limita la riduzione, smorzamento temporale in dB.
- La modalita Split sottrae un passa-banda scalato (o passa-alto per il tipo high-shelf) dal segnale completo, cosi viene ridotta solo la banda sibilante; la modalita Wide scala tutto il segnale.
- Un ritardo di look-ahead (comunicato come latenza) permette alla riduzione di partire prima dell'attacco della sibilante. Listen emette il segnale del rilevatore o quello rimosso.

Licenza: GPLv3. Tutto il codice e originale ed e scritto a partire da tecniche pubbliche.
