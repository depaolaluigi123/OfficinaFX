<details open>
<summary><b>EN English</b></summary>

# Officina Transient Shaper (`Otrn`)

Transient shaper with attack and sustain control, wideband or 4-band.
**Parameters**: `mode` (Wide | Multiband), `attack` (−100…+100 %), `attackSens` (0…100),
`attackDuration` (1…100 ms), `attackShape` (Sharp | Medium | Soft), `sustain` (−100…+100 %),
`sustainSens` (0…100), `sustainDuration` (20…2000 ms), `sustainShape`, `xover1..3` + per-band
`bandOnK`, `bandAttackK`, `bandSustainK` (multiband), `guard` (Off | Soft clip | Limiter: output protection),
`mix`, `outGain`, `listen` (Off | Attack only | Sustain only).
**DSP**: two envelope followers (fast and slow, attack-sensitive); attack signal = max(0, fast − slow);
sustain signal = max(0, slow − fast) on decaying parts; gain in dB = attack·k_a·attackSignal +
sustain·k_s·sustainSignal, limited to ±24 dB, shaped by duration/shape. Level-independent (works the same
on quiet and loud material).
**Tests**: on a decaying drum-like burst (exponential envelope), attack +100 increases the first 5 ms peak
by ≥ 3 dB while sustain level after 200 ms is unchanged (±1 dB); sustain −100 reduces the tail by ≥ 6 dB;
level independence: same relative change at −30 dBFS and −6 dBFS (±1 dB).

## Implementation notes

- Level-independent detection: a hold-peak envelope is compared with a fast follower (0.2 ms) and slow followers (`attackDuration`, `sustainDuration`); gains come from the dB difference between them with a dead zone set by the sensitivity. Shape (Sharp / Medium / Soft) selects the response curve and gain smoothing.
- Attack acts where the fast follower exceeds the slow one (onsets); Sustain acts on decays faster than `sustainDuration`.
- Amounts are scaled to +/-24 dB maximum. In Multiband mode the signal is split in 4 bands (Linkwitz-Riley), band amounts are added to the global Attack/Sustain amounts, a band can be switched off.
- Listen outputs the difference between processed and dry signal for the selected component.
- Output protection: Off, Soft clip (above 0.9) or Limiter (instant attack limiter with release). Zero latency.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
