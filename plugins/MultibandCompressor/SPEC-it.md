[English](SPEC.md) | **Italiano**

# Officina Multiband Compressor (`Omlt`)

Compressore/espansore multibanda con crossover opzionale a fase lineare e bande dinamiche mobili (EQ dinamico). 2-6 bande (`bands`, default 4) piu 2 bande dinamiche. Parametri, id e codici sono identici alla sezione inglese di questo documento (`SPEC.md`).

I parametri sono elencati nella sezione inglese; tutti i testi dell'interfaccia sono disponibili in inglese e in italiano.

## Note di implementazione

- Crossover: la fase minima usa il `Crossover` Linkwitz-Riley del quarto ordine di ofx_dsp; la fase lineare usa `LinearPhaseCrossover` (numero di tap dispari, circa 2047 a 44,1 kHz, scalato con la frequenza di campionamento, partizione 512). Latenza = (tap - 1) / 2 + 512 campioni (1535 a 44,1 kHz) piu il look-ahead; viene comunicata all'host e aggiornata quando cambiano `xoverMode` o `lookahead`.
- I kernel FIR sono ridisegnati da un piccolo thread di lavoro (controllo ogni 10 ms), mai sul thread audio. Dopo aver spostato un crossover in fase lineare, i nuovi kernel subentrano entro poche decine di millisecondi. Le bande oltre il numero attivo vengono sommate all'ultima banda attiva.
- Le frequenze di crossover sono rese crescenti con almeno 1/3 di ottava di distanza e limitate sotto Nyquist.
- Rilevatore: inseguitore di picco con hold (il tempo dipende dal limite inferiore della banda) e decadimento di 10 ms, alimentato dalla banda (`scK` = Band) o dal picco a banda larga (Wide). Il sidechain esterno e usato con `scSource` = External quando il bus sidechain e collegato.
- Calcolo del guadagno: curva di compressore con soft knee. `rangeK` < 0: rapporto `ratioK`, riduzione limitata a |range|. `rangeK` = 0: compressione senza limite (sicurezza a 24 dB). `rangeK` > 0: espansione verso l'alto; il guadagno e la curva speculare, limitata a +range. Attacco/rilascio nel dominio dB; il rilascio Auto si allunga fino a 4 volte se la banda riduce per circa un secondo. Smooth aggiunge un passa-basso del secondo ordine a 200 Hz sul segnale di guadagno.
- In fase lineare i guadagni sono ritardati della latenza FIR per restare allineati all'audio; il look-ahead ritarda l'audio fino a 10 ms davanti al rilevatore.
- Solo riproduce solo le bande in solo (il solo di una banda dinamica emette il passa-banda della banda); bypass elimina dinamica e guadagno della banda; mute la silenzia.
- Bande dinamiche: rilevatore passa-banda a `dynFreq`/`dynQ`, rapporto fisso 4:1, stessa convenzione di range delle bande, che pilota un filtro peaking (aggiornato ogni 8 campioni) il cui guadagno e `dynGain` + guadagno dinamico.
- Meter: sono disponibili 16 slot; picchi di ingresso/uscita e riduzioni delle bande ne usano 12.

Licenza: GPLv3. Tutto il codice e originale ed e scritto a partire da tecniche pubbliche.
