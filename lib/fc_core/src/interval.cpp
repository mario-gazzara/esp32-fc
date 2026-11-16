#include "interval.h"

bool Interval::isReady(uint32_t nowUs) {
  // Sottrazione tra unsigned: funziona anche quando micros() supera il
  // massimo di un uint32_t (dopo ~71 minuti) e ricomincia da 0. Esempio con
  // lastUs = 4294967000 e nowUs = 200: 200 - 4294967000 "fa il giro" e dà
  // 496, cioè proprio i µs passati.
  uint32_t elapsedUs = nowUs - lastUs;

  if (elapsedUs < periodUs) {
    return false; // il periodo non è ancora finito
  }

  // Di quanto siamo in ritardo rispetto alla scadenza.
  uint32_t lateUs = elapsedUs - periodUs;

  if (lateUs < periodUs) {
    // Ritardo piccolo: il prossimo periodo parte dalla scadenza teorica, non
    // da adesso. Così i ritardi non si sommano e la frequenza resta quella.
    lastUs += periodUs;
  } else {
    // Siamo indietro di più di un periodo intero: invece di recuperare con
    // tante volte di fila, ripartiamo da adesso.
    lastUs = nowUs;
  }

  return true;
}
