/**
 * Zona morta degli stick, in unità grezze CRSF (come in Betaflight): finché
 * lo stick resta entro questa distanza dal centro, il drone lo legge come
 * centrato. 0 = nessuna zona morta.
 */

export const DEADBAND_MAX = 100;

// Grezzi CRSF: 172-1811, 992 al centro.
export const CRSF_CENTER = 992;

/** Il testo di un campo: un intero 0-100, altrimenti null. */
export function parseDeadband(text: string): number | null {
  if (!/^\d+$/.test(text.trim())) return null;
  const value = Number(text);
  return value <= DEADBAND_MAX ? value : null;
}

/** Quanto lo stick è lontano dal centro: null se il canale non è mai arrivato. */
export function offsetFromCenter(raw: number | undefined): number | null {
  return raw === undefined || raw === 0 ? null : raw - CRSF_CENTER;
}
