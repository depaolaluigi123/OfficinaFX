[English](SPEC.md) | **Italiano**

# Officina Upward Downward Compressor (`Olev`)

Sollevamento dei livelli bassi, compressione dei livelli alti, livellatore lento e guardia gate opzionali, seguiti da un limitatore di picco: rende più forte il materiale debole e uniforma il livello.

Catena: guardia gate, livellatore AGC lento (obiettivo RMS -18 dB, +-12 dB, tre velocità), compressore verso l'alto (spinta fino a 24 dB al 100 %, mai sotto la soglia del gate), compressore verso il basso (rapporto da 1:1 a 10:1 con la quantità), guadagno d'uscita, limitatore di picco al tetto (l'uscita non lo supera mai). I livelli sono valori RMS (finestra di 50 ms).

Gli id dei parametri sono in `src/UpwardDownwardCompressorIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.
