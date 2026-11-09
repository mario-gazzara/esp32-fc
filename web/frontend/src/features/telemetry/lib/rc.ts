/**
 * I canali della radio. Il drone li manda grezzi, come arrivano dal protocollo
 * CRSF (172-1811, 992 al centro); qui li mostriamo in microsecondi (988-2012,
 * 1500 al centro), come fanno Betaflight e le radio EdgeTX.
 */

export const CHANNEL_COUNT = 16;

// Ordine AETR, quello di default di EdgeTX: i primi quattro sono gli stick.
export const ROLL = 0;
export const PITCH = 1;
export const THROTTLE = 2;
export const YAW = 3;

export const US_MIN = 988;
export const US_MAX = 2012;

const CRSF_CENTER = 992;

/** Il nome della funzione di ogni canale: Rollio, ..., AUX1-AUX12. */
export const CHANNEL_FUNCTIONS: readonly string[] = [
  "Rollio",
  "Beccheggio",
  "Gas",
  "Imbardata",
  ...Array.from({ length: CHANNEL_COUNT - 4 }, (_, i) => `AUX${i + 1}`),
];

/** Grezzo CRSF → µs. 0 vuol dire "mai ricevuto": null. */
export function crsfToUs(raw: number): number | null {
  if (raw === 0) {
    return null;
  }

  return Math.round(((raw - CRSF_CENTER) * 5) / 8 + 1500);
}

/** Dove sta un valore in µs tra minimo (0) e massimo (1). */
export function usPosition(us: number): number {
  return Math.min(1, Math.max(0, (us - US_MIN) / (US_MAX - US_MIN)));
}
