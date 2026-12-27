[English](SPEC.md) | **Italiano**

# Officina Slicer (`Oslc`)

Un gate ritmico con un sequencer a passi per livello, pan e filtro. VST3 e LV2, Fx Modulation.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Schema | 16 schemi pronti (Sedicesimi pieni, Ottavi, Tre e pausa, Quarti, Galoppo, Ottavi puntati, Due e pausa, Stacco: quelli del pedale della Rig Chain; Coppie legate, Accenti morbidi, Controtempo, Lunghe e corte, Discesa, Salita, Sincopato, Tenuta e scatti), Personale | Sedicesimi pieni |
| Lunghezza | 1..32 passi | 16 |
| Durata passo / Velocità libera (quando Durata passo è Spento) | valore di nota / 0,5..40 Hz | 1/16 / 8 |
| Swing / Durata gate | 0..75 % / 5..100 % | 0 / 62 |
| Attacco / Rilascio | 0,5..200 / 0,5..500 ms | 8 / 8 |
| Profondità / Accento | 0..100 % / 0..9 dB | 100 / 3 |
| Corsia pan, corsia filtro / Risonanza | sì/no / 0..100 % | no, no / 20 |
| Riparte da | Host, Ingresso (una nuova nota fa ripartire lo schema) | Host |
| Mix / Uscita | 0..100 % / -24..+12 dB | 100 / 0 |
| Per ogni passo 1..32 | livello, legatura, probabilità, pan, filtro, accento | 100, no, 100, 0, 100, no |

Livello e legatura dei passi valgono per lo schema Personale; modificandoli su uno schema pronto, questo viene prima copiato
in Personale. Probabilità, pan, filtro e accento valgono per tutti gli schemi. Il sorteggio dipende solo dalla posizione nel
brano, quindi la riproduzione si ripete identica. Preset: Default, Eighth Pulse, Swung Groove, Moving Filter.

## DSP
Un orologio a passi (agganciato alla posizione dell'host in riproduzione) apre e chiude un guadagno addolcito; le corsie di
pan e filtro agiscono dopo. Gli schemi 1..8 con le regolazioni predefinite sono uguali al pedale.

## Latenza
Nessuna.

## Limiti noti
Gli schemi pronti sono di 16 passi e si ripetono su lunghezze maggiori. Con Riparte da = Ingresso lo schema non è agganciato
all'host.
