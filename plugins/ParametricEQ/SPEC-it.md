[English](SPEC.md) | **Italiano**

# Officina Parametric EQ

Equalizzatore parametrico di punta della suite OfficinaFX. VST3, codice plugin `Opeq`, categoria Fx | EQ. Stereo, con l'interruttore `mono` comune a tutta la suite e il bypass dell'host.

## Caratteristiche

- 24 bande. Tipi: Campana, Shelf basso, Shelf alto, Taglio basso, Taglio alto, Notch, Passa-banda, Shelf inclinato, Passa-tutto.
- Pendenze dei tagli 6, 12, 18, 24, 30, 36, 48, 72, 96 dB/ott (cascate Butterworth; il Q aggiunge risonanza alla sezione piu' risonante). Shelf: la pendenza 6 dB/ott e' del primo ordine, le altre del secondo.
- Posizione per banda: Stereo, Sinistra, Destra, Centro (Mid), Laterale (Side).
- Bande dinamiche (Campana, Shelf basso, Shelf alto): soglia, gamma, attacco, rilascio.
- Tre modi di fase: Zero latenza (progetti bilineari), Naturale (progetti adattati all'analogico, sempre a latenza zero), Lineare (FIR simmetrico con convoluzione a partizioni, qualita' Bassa/Media/Alta/Massima).
- Analizzatore (Off, Pre, Post, Pre+Post; velocita'; gamma), memorie A/B con copia, auto gain, scala del guadagno (-200..+200 %), guadagno di ingresso/uscita, pan di uscita, inversione di polarita' S/D, carattere (Pulito, Sottile, Caldo).
- Interfaccia inglese / italiano, 8 preset di fabbrica.

## Parametri

Globali: `phaseMode`, `linearQuality`, `inGain`, `outGain`, `autoGain`, `gainScale`, `analyzer`, `analyzerSpeed`, `analyzerRange`, `abState`, `character`, `outPan`, `phaseInvL`, `phaseInvR`, piu' `mono` e `bypass`.

Per banda k = 1..24: `on<k>`, `type<k>`, `freq<k>`, `gain<k>`, `q<k>`, `slope<k>`, `place<k>`, `dyn<k>`, `dynThr<k>`, `dynRange<k>`, `dynAttack<k>`, `dynRelease<k>`.

## Note di implementazione

- Ogni banda deriva da un prototipo analogico. Zero latenza usa la trasformata bilineare con prewarping. Naturale usa per campane e shelf del secondo ordine il progetto biquad condiviso adattato al prototipo analogico (`ofx/dsp/EqKit.h`); i tagli usano poli adattati. Rispetto alla curva analogica la campana a 18 kHz e 44,1 kHz resta entro 0,5 dB fino a 0,9 x Nyquist (test).
- Motore IIR: blocchi da 32 campioni, doppia precisione, forma diretta II trasposta, smorzamento di 12 ms di frequenza, Q e guadagno. Le bande Mid/Side lavorano nel dominio M/S, quelle Sinistra/Destra nel dominio L/R.
- Modo Lineare: quattro convolutori a partizioni (S, D, Mid, Side) con kernel calcolati in un thread di lavoro dai moduli adattati (finestra Blackman-Harris) e scambiati senza lock con dissolvenza incrociata. Tap 2047 / 8191 / 16383 / 32767 (scalati con la frequenza di campionamento); latenza = dimensione partizione + (tap - 1) / 2, comunicata all'host. Le bande dinamiche in modo Lineare sono statiche (lo dice l'interfaccia).
- I cambi di modo e di qualita' usano una dissolvenza di 4 ms in uscita e in ingresso.
- Interruttore mono: si elabora solo la somma mono; le bande Sinistra, Destra e Side sono saltate e l'uscita e' identica sui due canali.
- L'auto gain compensa la risposta media (64 punti logaritmici, 20 Hz - 20 kHz, media di potenza), limitata a +-24 dB.
- L'uscita e' limitata da un limitatore morbido oltre +-16.

## Differenze rispetto alla nota di progetto

- Il carattere usa un saturatore tanh con anti-aliasing per primitiva invece del sovracampionamento 2x.
- La "dimensione FFT" della nota per la fase lineare e' realizzata come lunghezza del kernel (tap), con latenza di partizione separata.

## Test

Controlli condivisi (fuzz, andata e ritorno dello stato, mono, bypass, latenza, traduzioni, testo dei parametri, preset, editor) a 44,1 e 96 kHz, piu': campana contro la risposta di riferimento (+-0,1 dB), progetto adattato contro il prototipo analogico, simmetria e latenza della risposta all'impulso in fase lineare, lineare piatto = ritardo puro, tutte le pendenze di taglio un'ottava oltre la frequenza di taglio (+-1,5 dB, taglio basso e alto, Zero latenza e Naturale), banda Side lascia invariato un ingresso mono, l'auto gain mantiene l'RMS del rumore rosa entro 1 dB, banda dinamica, A/B, scala del guadagno, stadio di uscita, carattere.
