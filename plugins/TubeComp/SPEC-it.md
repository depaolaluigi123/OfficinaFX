[English](SPEC.md) | **Italiano**

# Officina Tube Comp (`Otcp`)

Compressore in stile valvolare (stadio di guadagno a taglio remoto) con sei costanti di tempo e modo centro/lati (M/S).

## Parametri

- Per canale: `inputL/R` -20...+20 dB, `thresholdL/R` 0...10 (soglia = -3 dB per passo), `timeConstantL/R` 1...6, `outputL/R` -20...+20 dB.
- Costanti di tempo (attacco / rilascio): 1 = 0,2 ms / 300 ms, 2 = 0,2 / 800, 3 = 0,4 / 2000, 4 = 0,4 / 500 poi 5000 (due stadi), 5 = 0,8 / 2000 poi 10000, 6 = 0,8 / 300, 4000 e 25000 (tre stadi).
- `link` (Left/Right | Linked: entrambi i canali usano i controlli di sinistra e un rilevatore comune | Mid/Side: il mid usa i controlli di sinistra, il side quelli di destra), `character` (Clean: knee 10 dB | Glue: knee 16 dB e armoniche di basso ordine extra che crescono con la riduzione), `drive` 0...100 % (colore valvolare), `mix`.

Tutti i plugin della suite hanno anche `mono` e il `bypass` dell'host. I nomi dei parametri sono in inglese; i testi della GUI sono in inglese/italiano.

## Note di implementazione

- Calcolo del guadagno: GR = e * (1 - 1/r(e)) con r(e) = 1 + e/3, dove e e' il livello sopra la soglia (knee morbido). Il rapporto cresce quindi col livello (circa 4:1 a +3 dB, oltre 30:1 a +15 dB con knee pulito). I rilasci a piu' stadi dividono la riduzione in componenti con tempi propri. Latenza zero; nessun fruscio.
- Differenza: in modo Linked i controlli del canale sinistro valgono per entrambi i canali (quelli di destra sono ignorati).

## GUI

Due strisce canale, capsule di vetro 'valvola' per la riduzione di guadagno con bagliore caldo, indicatori ingresso/uscita, sezione collegamento e colore; accento ottone.

## Test

Il rapporto effettivo cresce col livello; curva piatta sotto il knee e monotona; il mid/side comprime il side in modo indipendente; Left/Right indipendente contro Linked; le costanti di tempo danno tempi di recupero crescenti; comportamento di Glue; drive limitato e mix 0 = dry; piu' i controlli generici. Girano a 44,1 e 96 kHz.

Licenza: GPLv3. Tutto il codice e' originale e scritto con tecniche pubbliche.
