/**
 * I canali della radio. Il drone li manda grezzi, come arrivano dal protocollo
 * CRSF (172-1811, 992 al centro); qui li mostriamo in microsecondi (988-2012,
 * 1500 al centro), come fanno Betaflight e le radio EdgeTX.
 */

import type { ChannelMap } from "@/lib/drone/events";

export const CHANNEL_COUNT = 16;

export const US_MIN = 988;
export const US_MAX = 2012;

const CRSF_CENTER = 992;

export const FUNCTION_NAMES: Record<keyof ChannelMap, string> = {
  roll: "Rollio",
  pitch: "Beccheggio",
  throttle: "Gas",
  yaw: "Imbardata",
  arm: "Armamento",
  record: "Registrazione",
};

/**
 * Il nome della funzione di ogni canale secondo la mappa. Gli altri sono
 * AUX come in Betaflight (AUX1 = CH5); uno dei primi quattro non usato è
 * "Libero". null: canale senza un comando della mappa.
 */
export function channelFunctions(
  map: ChannelMap
): { name: string; role: keyof ChannelMap | null }[] {
  const roles = Object.entries(map) as [keyof ChannelMap, number][];

  return Array.from({ length: CHANNEL_COUNT }, (_, i) => {
    const role = roles.find(([, channel]) => channel === i)?.[0] ?? null;
    if (role !== null) return { name: FUNCTION_NAMES[role], role };
    return { name: i < 4 ? "Libero" : `AUX${i - 3}`, role };
  });
}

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
