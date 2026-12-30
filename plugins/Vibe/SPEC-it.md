[English](SPEC.md) | **Italiano**

# Officina Vibe (`Ovib`)

Il chorus e il vibrato pulsanti di quattro stadi passa-tutto sfalsati, illuminati da una lampada. VST3 e LV2, Fx Modulation.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Modo | Chorus, Vibrato | Chorus |
| Velocità / Sync | 0,5..10 Hz / Spento o valore di nota | 2,24 / Spento |
| Intensità, Asimmetria | 0..100 % | 70, 50 |
| Inerzia della lampada | 0..300 % | 100 |
| Centro / Apertura degli stadi | -2..+2 oct / 0..200 % | 0 / 100 |
| Retroazione / Drive | -90..+90 % / 0..100 % | 0 / 0 |
| Fase stereo (lato destro) | 0..180 gradi | 0 |
| Mix / Volume | 0..100 % / -12..+12 dB | 100 / 0 |

Preset: Default, Slow Throb, Deep Vibrato, Wide Swirl.

## DSP
Un oscillatore, deformato dall'asimmetria, accende una lampada che sale più in fretta di quanto scenda; la sua luce sposta le
frequenze di quattro stadi passa-tutto del primo ordine. Chorus miscela il risultato con l'ingresso, Vibrato dà solo il
segnale sfasato. Con Sync e il progetto in riproduzione la fase segue la posizione del brano.

## Latenza
Nessuna.

## Limiti noti
Modello comportamentale: le cellule fotosensibili non sono simulate componente per componente.
