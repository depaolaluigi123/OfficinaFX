<details open>
<summary><b>EN English</b></summary>

# Officina Upward Downward Compressor (`Olev`)

Low-level lifter, high-level compressor, optional slow leveling and gate guard, followed by a peak limiter: it makes quiet material louder and evens out the level.

Chain: gate guard, slow leveling AGC (RMS target -18 dB, +-12 dB, three speeds), upward compressor (boost up to 24 dB at 100 %, never below the gate threshold), downward compressor (ratio 1:1 to 10:1 with the amount), output gain, peak limiter at the ceiling (the output never exceeds it). Levels are RMS values (50 ms window).

Parameter ids are in `src/UpwardDownwardCompressorIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Upward Downward Compressor (`Olev`)

Sollevamento dei livelli bassi, compressione dei livelli alti, livellatore lento e guardia gate opzionali, seguiti da un limitatore di picco: rende più forte il materiale debole e uniforma il livello.

Catena: guardia gate, livellatore AGC lento (obiettivo RMS -18 dB, +-12 dB, tre velocità), compressore verso l'alto (spinta fino a 24 dB al 100 %, mai sotto la soglia del gate), compressore verso il basso (rapporto da 1:1 a 10:1 con la quantità), guadagno d'uscita, limitatore di picco al tetto (l'uscita non lo supera mai). I livelli sono valori RMS (finestra di 50 ms).

Gli id dei parametri sono in `src/UpwardDownwardCompressorIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
