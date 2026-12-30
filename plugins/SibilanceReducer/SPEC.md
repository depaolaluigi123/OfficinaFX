<details open>
<summary><b>EN English</b></summary>

# Officina Sibilance Reducer (`Odes`)

**Parameters**: `detLow`/`detHigh` (detection band 1…16 kHz), `suppLow`/`suppHigh` (suppression band,
linkable to detection: `linkBands`), `mode` (Split: reduce only the suppression band (dynamic EQ) |
Wide: reduce the whole signal), `filterShape` (Band | High-shelf), `threshold` (−60…0) or
`autoThreshold` (bool: threshold tracks the signal's broadband level so the relative sibilance amount is
controlled: detector = band level − broadband level), `ratio` (1…20), `range` (0…−24 dB max reduction),
`attack` (0.1…20 ms), `release` (5…500 ms), `lookahead` (0…5 ms), `listen` (Off | Detector | Removed signal),
`mix`, `outGain`.
**Tests**: 7 kHz tone at −10 dBFS with threshold −30 is reduced by ≥ 6 dB; 500 Hz tone unaffected (±0.2 dB)
in Split mode; in Wide mode the 500 Hz component of a mix is also reduced while sibilance occurs;
Split null: no reduction → output equals input.

## Implementation notes

- Detection band: high-pass + low-pass state-variable filters around `frequency`; stereo-linked peak detectors.
- `autoThreshold` makes the threshold relative: the detected band level is compared with the broadband level (quiet floor at -70 dB) so the reduction follows the sibilance-to-body ratio.
- Gain computer: soft knee 4 dB, `range` clamps the reduction, time-smoothed in dB.
- Split mode subtracts a scaled band-pass (or high-pass for the high-shelf type) from the full signal, so only the sibilant band is reduced; Wide mode scales the whole signal.
- A look-ahead delay (reported as latency) lets the reduction start before the sibilant onset. Listen outputs either the detector signal or the removed signal.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
