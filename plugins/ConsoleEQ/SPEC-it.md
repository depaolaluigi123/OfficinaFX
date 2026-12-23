[English](SPEC.md) | **Italiano**

# Officina Console EQ (`Ocnq`, Fx|EQ)

Equalizzatore a quattro bande da canale, con filtri passa-alto e passa-basso e due caratteri. Interfaccia color ottone (800 x 480).

## Controlli
| Id | Significato |
|---|---|
| `flavour` | Q dipendente dal guadagno (gli shelf hanno un leggero sovraelongamento, il Q delle campane si stringe con il guadagno) o Q costante (Q degli shelf 0,6, Q delle campane costante) |
| `hpf` | Passa-alto, 15-350 Hz, 18 dB/ott; "Off" sotto 15,7 Hz |
| `lpf` | Passa-basso, 3-24 kHz, 12 dB/ott; "Off" da 23 kHz in su |
| `lfGain` `lfFreq` `lfBell` | Banda bassa, +-16 dB, shelf o campana |
| `lmfGain` `lmfFreq` `lmfQ` `lmfDiv3` | Campana medio-bassa; `lmfDiv3` divide la frequenza per 3 |
| `hmfGain` `hmfFreq` `hmfQ` `hmfMul3` | Campana medio-alta; `hmfMul3` moltiplica la frequenza per 3 |
| `hfGain` `hfFreq` `hfBell` | Banda alta, shelf o campana |
| `eqIn` | EQ inserito/escluso (le quattro bande sfumano, i filtri restano) |
| `phaseRev` | Inversione di fase |
| `outGain` `analog` | Guadagno d'uscita (+-20 dB) e saturazione leggera (anti-alias, latenza zero) |

Più i comandi comuni `mono` e `bypass` dell'host.

## Note DSP
Bande biquad progettate dai prototipi analogici: bilineare sotto 1/16 della frequenza di campionamento, adattamento del
modulo logaritmico sopra, così campane e shelf restano entro 0,5 dB dal prototipo fino a 0,9 x Nyquist a 44,1 e 96 kHz.
I cambi di parametro scorrono in circa 12 ms. La saturazione usa l'anti-derivata di primo ordine (niente oversampling, latenza zero).

## Test
Controlli comuni (fuzz, salvataggio stato, mono, bypass, latenza, traduzioni, testo dei parametri, preset, editor) più:
pendenze e frequenze di taglio dei filtri, sovraelongamento degli shelf (Q dipendente dal guadagno 0,78 dB, Q costante circa 0), Q dei due
caratteri, selettori di gamma, precisione alle alte frequenze, annullamento a piatto (< -120 dB), eqIn, polarità, analog.

## Preset
Default e sei preset di fabbrica con valori propri.
