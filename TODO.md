# TODO

Punti aperti di CVL, ordinati per priorità (Critica / Alta / Media / Bassa).
Qui non ci sono bug noti: sono decisioni in sospeso e miglioramenti rimandati,
tenuti di proposito fuori dal README.

## Media

- **Test mancanti** (dettagli e motivazioni in `tests/README.md`):
  - `enhance` e `denoising` sono ora bloccati da valori di regressione (somme
    dei pixel uguali con OpenCV 4.15 e 5.1), non da output di riferimento
    verificati a mano; `subpixel "new"` resta coperto solo da smoke test.
  - Aggiungere `tests/data/` con un'immagine reale di scacchiera e i corner
    attesi: `chessboard::get` e le funzioni stereo `pose::*` sono verificate
    solo su dati sintetici con risposta nota.
  - Death test basati su `fork` per i percorsi di `log::error()`, compresi i
    controlli aggiunti nella revisione del 2026-07-16: numero di immagini e di
    medie locali nel deflickering, validazione della maschera in `threshold::*`,
    controllo del tipo in `starflag`, limite sul frame in `corners_t`,
    validazione del modo in `contours::get`.

- **Rendere la libreria thread-safe.** Oggi non lo è per tre stati condivisi:
  la palette dei colori inizializzata al primo uso (`colors`), i parametri
  globali del detector in `subpixel` e il registro delle finestre di `window_t`.

## Bassa

- **`utils::medianFirstNNDistance` con un solo elemento restituisce `FLT_MAX`**
  (comportamento documentato: un solo blob → un solo cluster in
  `clustering::NN`). Valutare se un giorno serva un contratto più esplicito.
