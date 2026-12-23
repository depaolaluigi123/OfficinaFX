[English](SPEC.md) | **Italiano**

# Officina Graphic EQ

Equalizzatore grafico da 4 a 31 bande con frequenze modificabili. VST3, codice plugin `Ogeq`, categoria Fx | EQ. Stereo, con l'interruttore `mono` comune a tutta la suite e il bypass dell'host. Latenza zero.

## Parametri

- `bands`: numero di bande in uso: 4, 5, 6, 7, 8, 10, 12, 15, 20, 24, 30 (predefinito) o 31.
- `band1` ... `band31`: guadagno di ogni banda in dB (-48..+48, di fatto limitato da `range`). Governano Sinistra (o Mid, o entrambi i canali se collegati). Le bande oltre `bands` sono ignorate.
- `bandR1` ... `bandR31`: il secondo gruppo, che governa Destra (o Side).
- `freq1` ... `freq31`: frequenza di ogni banda, comune ai due gruppi: Auto (il minimo della corsa, predefinito) oppure 19,5 Hz..20 kHz. Auto e' la frequenza predefinita di quella banda per il valore attuale di `bands`: terzi di ottava ISO con 30 (25 Hz..20 kHz) e 31 (20 Hz..20 kHz) bande, ottave con 10, due terzi di ottava con 15, mezze ottave con 20; gli altri numeri sono equispaziati (4 bande: 80, 400, 2000, 10000 Hz).
- `linkMode`: Collegati (il primo gruppo governa entrambi i canali, il secondo e' ignorato) | L/R | M/S.
- `range`: 12, 18, 24, 30, 36, 42 o 48 dB. I guadagni oltre la gamma sono limitati e i cursori seguono la gamma.
- `qMode`: Q costante | Q proporzionale. Costante usa `q` cosi' com'e'. Proporzionale lo moltiplica per un fattore che cresce col guadagno (0,4 a 0 dB, 0,7 a 6 dB, 1,0 a 12 dB, massimo 1,5): le campane sono larghe per piccoli interventi e si stringono quando il guadagno sale.
- `q`: 1..10 (predefinito 3), riferito a bande da un terzo di ottava. Con meno bande viene moltiplicato per (3 x distanza in ottave)^-0,6: le campane si allargano con la distanza tra le bande e non lasciano buchi.
- `scale`: -100..+100 %, moltiplica tutti i guadagni (i valori negativi invertono la curva).
- `outGain`: -18..+18 dB.
- `flatten`: pulsante momentaneo che porta a 0 dB tutte le bande di entrambi i gruppi.
- `hpf`, `lpf`: filtri Butterworth da 12 dB/ott; il minimo di `hpf` (10 Hz) e il massimo di `lpf` (22 kHz) significano Off.

## Editor

La casella sotto ogni cursore mostra la frequenza: si trascina, si usa la rotella o si scrive il valore con il clic destro; il doppio clic torna alla predefinita. `Freq. predefinite` lo fa per tutte le bande. Scegliendo il numero di bande nell'editor si ripristinano anche le frequenze predefinite e i nuovi cursori vengono messi sulla curva disegnata dai vecchi. Cambiando `bands` dall'host (automazione) cambia solo la disposizione e le frequenze personalizzate restano.

## Compatibilita'

Sessioni e preset salvati prima dell'esistenza di `bands` si aprono con 30 bande alle frequenze ISO e suonano uguali. La corsa del guadagno delle bande era +-18 dB e ora e' +-48 dB: l'automazione gia' scritta per i guadagni delle bande e' salvata dall'host come frazione della corsa e va riscritta. Vale anche per l'automazione di `range`, che aveva due scelte.

## Note di implementazione

- Ogni banda attiva e' un biquad a campana (doppia precisione, forma diretta II trasposta). Le bande a 0 dB sono saltate e il loro stato azzerato: un'impostazione piatta (bande a 0, scala o guadagni nulli, filtri spenti, uscita a 0 dB) e' un null esatto bit per bit.
- Guadagni, Q, frequenze delle bande e dei filtri sono smorzati una volta per blocco di 32 campioni.
- M/S: Mid = (L+R)/2 e Side = (L-R)/2 sono filtrati con il primo e il secondo gruppo e ricombinati; la conversione e' saltata finche' entrambi i gruppi sono neutri.
- Interruttore mono: si filtra solo la somma mono con il primo gruppo; i due canali escono identici.
- L'uscita e' limitata da un limitatore morbido oltre +-16.

## Limite noto

I filtri a campana usano il progetto biquad condiviso adattato al prototipo analogico (`ofx/dsp/EqKit.h`) invece della sola trasformata bilineare, quindi le bande vicine a Nyquist non vengono compresse: la coppia 16 kHz / 20 kHz a 44,1 kHz rispetta il requisito di 2 dB di ondulazione come ogni altra coppia adiacente, verificato per tutte le coppie.

## Test

Controlli condivisi a 44,1 e 96 kHz, piu': l'impostazione piatta e' un null esatto bit per bit in ogni modo di collegamento e di Q, risposta della banda contro la curva analitica, bande adiacenti a +6 dB con Q proporzionale con ondulazione combinata al massimo di 2 dB tra i centri (ogni coppia adiacente per ogni numero di bande e una fila completa di 30 bande fino a 8 kHz), la Q proporzionale si restringe col guadagno mentre la costante no, instradamento dei gruppi in Collegati, L/R e M/S, ogni gamma, scala e guadagno di uscita, poche bande e frequenze personalizzate contro la curva analitica, cambio del numero di bande che conserva la curva, sessioni senza `bands`, flatten, frequenze di taglio di passa-alto / passa-basso, cambi senza click, latenza zero.
