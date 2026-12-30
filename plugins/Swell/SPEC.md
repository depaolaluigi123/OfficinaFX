<details open>
<summary><b>EN English</b></summary>

# Officina Swell (`Oswl`)

An automatic volume swell: every new note starts from silence and grows. VST3 and LV2, Fx Dynamics, optional sidechain.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Attack / Attack sync | 5..8000 ms / Off or note value (at most 16 s) | 404 / Off |
| Curve | Linear, Exponential, S shape | Linear |
| Sensitivity | 0..100 % | 50 |
| Retrigger | Every note, After silence | Every note |
| Threshold / Hold / Release | -80..-10 dB / 0..500 ms / 5..2000 ms | -50 / 0 / 50 |
| Depth | 0..100 % | 100 |
| Filter amount / Resonance (opens with the swell) | 0..100 % | 0 / 20 |
| Look ahead | 0..10 ms | 0 |
| Trigger source | Input, Sidechain | Input |
| Mix / Output | 0..100 % / -24..+12 dB | 100 / 0 |

Factory presets: Default, Bowed, Soft Pick, Opening Filter.

## DSP
A fast and a slow envelope follower find new notes (at least 120 ms apart); each one restarts a ramp that drives the gain.
Below the threshold, after the hold time, the ramp returns to zero in the release time. At its default settings it equals the
Swell pedal of the Rig Chain.

## Latency
The look ahead time, reported to the host; 0 by default. It delays the sound so the ramp is already at zero when the attack
arrives.

## Known limits
Notes closer than 120 ms share one swell. Legato notes without a level jump do not retrigger. Without look ahead a short part
of the pick is heard.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Swell (`Oswl`)

Uno swell automatico di volume: ogni nuova nota parte dal silenzio e cresce. VST3 e LV2, Fx Dynamics, sidechain opzionale.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Attacco / Sync attacco | 5..8000 ms / Spento o valore di nota (al massimo 16 s) | 404 / Spento |
| Curva | Lineare, Esponenziale, A esse | Lineare |
| Sensibilità | 0..100 % | 50 |
| Nuovo innesco | Ogni nota, Dopo il silenzio | Ogni nota |
| Soglia / Tenuta / Rilascio | -80..-10 dB / 0..500 ms / 5..2000 ms | -50 / 0 / 50 |
| Profondità | 0..100 % | 100 |
| Filtro quantità / Risonanza (si apre con lo swell) | 0..100 % | 0 / 20 |
| Anticipo | 0..10 ms | 0 |
| Innesco da | Ingresso, Sidechain | Ingresso |
| Mix / Uscita | 0..100 % / -24..+12 dB | 100 / 0 |

Preset: Default, Bowed, Soft Pick, Opening Filter.

## DSP
Un inseguitore di inviluppo veloce e uno lento trovano le nuove note (distanti almeno 120 ms); ognuna fa ripartire una rampa
che comanda il guadagno. Sotto la soglia, finita la tenuta, la rampa torna a zero nel tempo di rilascio. Con le regolazioni
predefinite è uguale al pedale Swell della Rig Chain.

## Latenza
Il tempo di anticipo, dichiarato all'host; 0 in partenza. Ritarda il suono così che la rampa sia già a zero quando arriva
l'attacco.

## Limiti noti
Note più vicine di 120 ms condividono un solo swell. Le note legate senza salto di livello non reinnescano. Senza anticipo si
sente un breve tratto della pennata.

</details>
