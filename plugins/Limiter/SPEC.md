<details open>
<summary><b>EN English</b></summary>

# Officina Limiter (`Omax`)

Look-ahead brickwall peak limiter for loudness, single-band or multiband, with true-peak and dither.

**Parameters**: `mode` (Single | Multiband), `threshold` (−50…0 dB, 0; input gain = −threshold),
`ceiling` (−30…0 dB, −0.3), `linkFaders` (bool; moving threshold keeps ceiling-relative gain),
`release` (0.1…1000 ms, 30), `autoRelease` (Off | Smooth | Fast: program-dependent release),
`character` (Transparent | Punchy | Warm: Transparent = pure limiter; Punchy = 1 ms longer attack + faster
release on transients; Warm = adds soft-clip stage before the limiter with ≤ 1 dB of the reduction),
`truePeak` (bool, oversampled 4x detection), `lookahead` (fixed 1.5 ms when Single, 3 ms Multiband),
`softKnee` (0…6 dB), `enhance` (0…100 %: blends a gentle soft saturation before limiting),
`autoGain` (bool: monitoring helper, compensates output by −(gain applied) so the user can A/B at equal level),
`ditherBits` (Off | 24 | 20 | 16), `ditherShape` (TPDF flat | Shaped 1 | Shaped 2),
`bandsN` (3…5, 4) + `xover1..4`, per-band `bandGainK` (−12…+12 dB, 0), `bandReleaseK` (×0.25…×4 of global),
`bandPriorityK` (0…100 %: weights how much of the total gain reduction the band takes; implemented by
scaling per-band detector levels before the shared ceiling stage), `bandSoloK`.

**DSP**: input gain → (multiband split → per-band limiter driven by `priority`, then final full-band safety
limiter) → limiter with look-ahead gain computer (minimum-hold envelope over the look-ahead window,
smoothed by a release filter, attack = look-ahead ramp so output never exceeds ceiling) → true-peak stage →
dither → output. The output must never exceed `ceiling` (sample peak, and true peak when enabled, within 0.1 dB).

**GUI**: big vertical sliders Threshold / Ceiling / Release, gain-reduction history graph (scrolling),
input/output meters with peak hold, true-peak readout; multiband page with band strips.

**Tests**: ceiling never exceeded with full-scale noise + 12 dB gain (sample peak ≤ ceiling+0.01 dB; true
peak ≤ ceiling+0.1 dB with truePeak on); sine below threshold passes unchanged (±0.05 dB, delayed by latency);
dither on 16 bit: output quantised to 16-bit grid; latency reported correctly; multiband sum flat with no
limiting.

## Implementation notes

- The `lookahead` parameter of the spec is not exposed: the look-ahead is fixed (1.5 ms single, 3 ms multiband stage plus the final stage).
- Limiter: required gain reduction -> sliding minimum over the look-ahead window -> release smoothing -> moving average of length equal to the look-ahead, so the gain never rises above what a future peak allows. Soft knee starts at threshold - knee / 2.
- The input gain is `-threshold`; with `linkFaders` it is `ceiling - threshold`, i.e. the threshold is relative to the ceiling.
- True peak: 4x oversampled detector (group delay 6 samples is added to the latency) with 0.1 dB of extra headroom, so the true peak stays within ceiling + 0.1 dB.
- Auto release: Smooth lengthens the release with sustained reduction, Fast shortens it. Punchy adds 1 ms attack and shorter release on transients. Warm applies a soft clip (at most 1 dB).
- Multiband: Linkwitz-Riley split into 3-5 bands, band gain, solo, one limiter per band; `bandPriorityK` scales the gain reduction (in dB) taken by the band; a final full-band limiter guarantees the ceiling.
- Dither is applied to the output: TPDF flat or noise-shaped (Mild / Strong), 16/20/24 bits; in mono one dithered signal feeds both channels.
- `autoGain` compensates the output by the applied input gain for equal-level comparison.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Limiter (`Omax`)

Limitatore di picco brickwall con look-ahead per la loudness, a banda singola o multibanda, con true peak e dither. Parametri, id e codici sono identici alla sezione inglese (`SPEC.md`). L'uscita non supera mai `ceiling` (picco campione; true peak entro 0,1 dB con truePeak attivo).

I parametri sono elencati nella sezione inglese; tutti i testi dell'interfaccia sono disponibili in inglese e in italiano.

## Note di implementazione

- Il parametro `lookahead` della specifica non e esposto: il look-ahead e fisso (1,5 ms in Single, 3 ms nello stadio multibanda piu lo stadio finale).
- Limitatore: riduzione richiesta -> minimo scorrevole sulla finestra di look-ahead -> smorzamento del rilascio -> media mobile lunga quanto il look-ahead, cosi il guadagno non supera mai quanto consentito da un picco futuro. Il soft knee inizia a soglia - knee / 2.
- Il guadagno d'ingresso e `-threshold`; con `linkFaders` e `ceiling - threshold`, cioe la soglia e relativa al ceiling.
- True peak: rilevatore sovracampionato 4x (il ritardo di gruppo di 6 campioni si aggiunge alla latenza) con 0,1 dB di margine, cosi il true peak resta entro ceiling + 0,1 dB.
- Auto release: Smooth allunga il rilascio con riduzione prolungata, Fast lo accorcia. Punchy aggiunge 1 ms di attacco e rilascio piu breve sui transienti. Warm applica un soft clip (al massimo 1 dB).
- Multibanda: divisione Linkwitz-Riley in 3-5 bande, guadagno di banda, solo, un limitatore per banda; `bandPriorityK` scala la riduzione (in dB) assunta dalla banda; un limitatore finale a banda intera garantisce il ceiling.
- Il dither e applicato all'uscita: TPDF piatto o con shaping (Mild / Strong), 16/20/24 bit; in mono un solo segnale con dither alimenta entrambi i canali.
- `autoGain` compensa l'uscita con il guadagno d'ingresso applicato per confrontare a pari livello.

Licenza: GPLv3. Tutto il codice e originale ed e scritto a partire da tecniche pubbliche.

</details>
