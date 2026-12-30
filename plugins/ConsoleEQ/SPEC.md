<details open>
<summary><b>EN English</b></summary>

# Officina Console EQ (`Ocnq`, Fx|EQ)

Four-band channel-strip EQ with high-pass and low-pass filters and two flavours. Brass-coloured GUI (800 x 480).

## Controls
| Id | Meaning |
|---|---|
| `flavour` | Gain-dependent Q (shelves overshoot slightly, bell Q narrows with gain) or Constant Q (shelf Q 0.6, constant bell Q) |
| `hpf` | High-pass, 15-350 Hz, 18 dB/oct (1st + 2nd order); "Off" below 15.7 Hz |
| `lpf` | Low-pass, 3-24 kHz, 12 dB/oct; "Off" at 23 kHz and above |
| `lfGain` `lfFreq` `lfBell` | Low band, +-16 dB, shelf or bell |
| `lmfGain` `lmfFreq` `lmfQ` `lmfDiv3` | Low-mid bell; `lmfDiv3` divides the frequency by 3 |
| `hmfGain` `hmfFreq` `hmfQ` `hmfMul3` | High-mid bell; `hmfMul3` multiplies the frequency by 3 |
| `hfGain` `hfFreq` `hfBell` | High band, shelf or bell |
| `eqIn` | EQ in/out (the four bands are cross-faded, the filters stay) |
| `phaseRev` | Polarity reverse |
| `outGain` `analog` | Output gain (+-20 dB) and a subtle saturation (anti-aliased, zero latency) |

Plus the suite-wide `mono` and host `bypass`.

## DSP notes
Biquad bands designed from their analog prototypes: bilinear below 1/16 of the sample rate, a log-magnitude fit above,
so bells and shelves stay within 0.5 dB of the prototype up to 0.9 x Nyquist at 44.1 and 96 kHz. Parameter changes glide
over about 12 ms. The saturation is first-order anti-derivative anti-aliased (no oversampling, no latency).

## Tests
Shared checks (fuzz, state round trip, mono, bypass, latency, translations, parameter text, presets, editor) plus: filter
slopes and corner frequencies, shelf overshoot (Gain-dependent Q 0.78 dB, Constant Q about 0), Q behaviour of both flavours, the
frequency range switches, high-frequency accuracy, flat null (< -120 dB), eqIn, polarity, analog.

## Presets
Default, plus six factory presets with our own values.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
