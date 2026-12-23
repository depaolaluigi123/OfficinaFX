[English](SPEC.md) | **Italiano**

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
