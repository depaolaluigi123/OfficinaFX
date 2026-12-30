<details open>
<summary><b>EN English</b></summary>

# Officina Rotary Speaker (`Orot`)

The sound of a speaker with a rotating high-frequency horn and a rotating low-frequency drum, picked up by two microphones.
VST3 and LV2, Fx Modulation, mono/stereo.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Speed | Brake, Slow, Fast | Slow |
| Horn slow / fast | 0.2..2 / 3..10 Hz | 0.8 / 6.7 |
| Drum slow / fast | 0.2..2 / 3..10 Hz | 0.7 / 5.7 |
| Horn spin up / down | 0.05..5 s | 0.3 |
| Drum spin up / down | 0.05..8 s | 1.3 |
| Crossover | 300..2000 Hz | 800 |
| Drive | 0..100 % | 20 |
| Tone | -12..+12 dB high shelf at 2.5 kHz | 0 |
| Horn/drum balance | 0..100 % | 50 |
| Mic distance / angle / width | 0..100 % / 0..180 deg / 0..100 % | 30 / 90 / 100 |
| Cabinet (colour and early reflections) | 0..100 % | 0 |
| Horn and drum doppler, level depth | 0..200 % | 100 |
| Mix, Output | 0..100 %, -24..+12 dB | 100, 0 |
| MIDI switch | Off, Mod wheel (64 and above = fast), Sustain pedal (each press toggles) | Off |

Changing Speed cancels the MIDI choice. Factory presets: Default, Fast Organ, Gentle Guitar, Overdriven Cabinet, Wide Room.

## DSP
Drive (4x oversampled) -> crossover -> each band through a modulated delay (doppler) and level modulation, computed for both
microphones -> balance, cabinet, width, tone, mix. Rotor speeds approach their target with separate spin up and down times.

## Latency
That of the oversampler (60 samples at 44.1 kHz), reported; the dry signal is delayed to match.

## Known limits
The model is geometric and simplified: no directivity filtering of the horn and only three early reflections per side.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Rotary Speaker (`Orot`)

Il suono di un diffusore con una tromba rotante per gli acuti e un tamburo rotante per i bassi, ripresi da due microfoni.
VST3 e LV2, Fx Modulation, mono/stereo.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Velocità | Freno, Lento, Veloce | Lento |
| Tromba lenta / veloce | 0,2..2 / 3..10 Hz | 0,8 / 6,7 |
| Tamburo lento / veloce | 0,2..2 / 3..10 Hz | 0,7 / 5,7 |
| Avvio / frenata tromba | 0,05..5 s | 0,3 |
| Avvio / frenata tamburo | 0,05..8 s | 1,3 |
| Crossover | 300..2000 Hz | 800 |
| Drive | 0..100 % | 20 |
| Tono | -12..+12 dB, shelf alto a 2,5 kHz | 0 |
| Bilancio tromba/tamburo | 0..100 % | 50 |
| Distanza / angolo / larghezza microfoni | 0..100 % / 0..180 gradi / 0..100 % | 30 / 90 / 100 |
| Mobile (colore e prime riflessioni) | 0..100 % | 0 |
| Doppler e profondità di livello di tromba e tamburo | 0..200 % | 100 |
| Mix, Uscita | 0..100 %, -24..+12 dB | 100, 0 |
| Cambio via MIDI | Spento, ruota di modulazione (da 64 = veloce), pedale sustain (ogni pressione alterna) | Spento |

Cambiando Velocità si annulla la scelta fatta via MIDI. Preset: Default, Fast Organ, Gentle Guitar, Overdriven Cabinet, Wide Room.

## DSP
Drive (sovracampionato 4x) -> crossover -> ogni banda passa per un ritardo modulato (doppler) e una modulazione di livello,
calcolati per i due microfoni -> bilancio, mobile, larghezza, tono, mix. I rotori raggiungono la velocità scelta con tempi
separati di avvio e frenata.

## Latenza
Quella del sovracampionatore (60 campioni a 44,1 kHz), dichiarata; il segnale diretto è ritardato di conseguenza.

## Limiti noti
Il modello è geometrico e semplificato: la tromba non ha un filtro di direttività e ci sono solo tre riflessioni per lato.

</details>
