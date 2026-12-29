# TODO

Punti aperti di CVL, ordinati per priorità (Critica / Alta / Media / Bassa).
Qui non ci sono bug noti: sono decisioni in sospeso e miglioramenti rimandati,
tenuti di proposito fuori dal README.

## Media

- **Test mancanti** (dettagli e motivazioni in `tests/README.md`):
  - `enhance` e `denoising` sono ora bloccati da valori di regressione (somme
    dei pixel ottenute con OpenCV 5.1), non da output di riferimento
    verificati a mano; `subpixel "new"` resta coperto solo da smoke test.
  - Aggiungere `tests/data/` con un'immagine reale di scacchiera e i corner
    attesi: `chessboard::get` e le funzioni stereo `pose::*` sono verificate
    solo su dati sintetici con risposta nota.
  - Death test basati su `fork` per i percorsi di `log::error()`, compresi i
    controlli aggiunti nella revisione del 2026-07-16: numero di immagini e di
    medie locali nel deflickering, validazione della maschera in `threshold::*`,
    controllo del tipo in `starflag`, limite sul frame in `corners_t`,
    validazione del modo in `contours::get`.

- **Linux.** La libreria è sviluppata e provata solo su macOS: rieseguire
  `make test`, `make test_asan` (con `detect_leaks=1`) e `make lint` su Linux,
  e compilare con GCC.

- **OpenCV 4 prima della 4.12.** Con la 4.15 la suite passa per intero. Le
  versioni precedenti alla 4.12 usano in `threshold::utils::otsu` un calcolo
  proprio, confrontato con quello di OpenCV ma mai compilato con una di quelle
  versioni.

- **Rendere la libreria thread-safe.** Oggi non lo è per cinque stati condivisi:
  la palette dei colori inizializzata al primo uso (`colors`), i parametri
  globali del detector in `subpixel`, il registro delle finestre di `window_t`,
  il generatore casuale `utils::rng()` e il tipo di baricentro
  `blob_t::baricenterType`.

- **Watershed: ripetere la prova sulle zanzare con la maschera dilatata.**
  In `blobsplitting::get` il vecchio cerchio di raggio proporzionale alla
  massa tagliava i blob allungati (issue #2): una barra di
  240x4 pixel con due nuclei più chiari passa da 960 a 62 pixel (498 con il
  rettangolo). Il 2026-12-23 è stato provato `blob_t::roi` con un margine, e poi
  tolto: con 8 pixel di margine i blob piccoli si allargano nel rumore.
  Prova con `idra` su `20261110_ACQ002` (zanzare, 81 frame, splitting e watershed
  accesi), su 1941 blob isolati e non divisi, rispetto allo splitting spento:

  | Area incerta | Spostamento medio | massimo | Area media |
  |---|---|---|---|
  | cerchio | 0.16 px | 1.63 px | +15% |
  | `roi` + 8 pixel | 0.34 px | 3.38 px | +41% |
  | `roi` + 3 pixel | 0.24 px | 2.38 px | +29% |
  | `roi` + 1 pixel | 0.10 px | 0.79 px | +9% |

  Su due sequenze di uccelli in volo (`TO_DARK`), anche per i blob divisi,
  lo spostamento medio è minore dilatando la maschera iniziale di un pixel
  che allargando il rettangolo di un pixel. Manca il confronto su
  `20261110_ACQ002` con la stessa maschera.

## Bassa

- **`cv::LUT` a 16 bit in `convert::from16to8` (da verificare).** Da OpenCV 5
  `cv::LUT` accetta ingressi a 16 bit con una tabella di 65536 valori. Misurare
  se conviene rispetto a `convertTo` nelle modalità con taglio delle code
  (`LINEAR_CUTWINGS`, `LINEAR_CUTEXTREMAL`): a priori il guadagno è quasi nullo.

- **`utils::medianFirstNNDistance` con un solo elemento restituisce `FLT_MAX`**
  (comportamento documentato: un solo blob → un solo cluster in
  `clustering::NN`). Valutare se un giorno serva un contratto più esplicito.

- **Nota `TODO` nel codice.** In `subpixel.hpp` (`findKeyPoints`) manca il
  controllo che tutte le feature map abbiano la stessa dimensione.
