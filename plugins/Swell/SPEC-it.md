[English](SPEC.md) | **Italiano**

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
