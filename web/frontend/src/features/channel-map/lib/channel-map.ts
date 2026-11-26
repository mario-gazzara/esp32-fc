/**
 * Su quale canale della radio arriva ogni comando. Gli indici partono da 0
 * (0 = CH1), come nel firmware.
 */

import type { ChannelMap } from "@/lib/drone/events";

export type Role = keyof ChannelMap;

export const ROLES: readonly Role[] = [
  "roll",
  "pitch",
  "throttle",
  "yaw",
  "arm",
  "record",
];

export const ROLE_LABELS: Record<Role, string> = {
  roll: "Roll",
  pitch: "Pitch",
  throttle: "Gas",
  yaw: "Yaw",
  arm: "Armamento",
  record: "Registrazione",
};

export const CHANNEL_OPTIONS = Array.from({ length: 16 }, (_, i) => ({
  value: i,
  label: `CH${i + 1}`,
}));

/** I canali usati da più di un comando, con i comandi: vuoto se va bene. */
export function duplicateChannels(
  map: ChannelMap
): { channel: number; roles: Role[] }[] {
  const byChannel = new Map<number, Role[]>();
  for (const role of ROLES) {
    byChannel.set(map[role], [...(byChannel.get(map[role]) ?? []), role]);
  }

  return [...byChannel]
    .filter(([, roles]) => roles.length > 1)
    .map(([channel, roles]) => ({ channel, roles }));
}

/**
 * L'ordine degli stick nei primi quattro canali, come lo scrivono le radio:
 * A rollio, E beccheggio, T gas, R imbardata ("AETR", "TAER"...). null se gli
 * stick non sono tutti su CH1-CH4.
 */
export function stickOrder(map: ChannelMap): string | null {
  const letters: [number, string][] = [
    [map.roll, "A"],
    [map.pitch, "E"],
    [map.throttle, "T"],
    [map.yaw, "R"],
  ];
  if (letters.some(([channel]) => channel > 3)) return null;

  return letters
    .sort(([a], [b]) => a - b)
    .map(([, letter]) => letter)
    .join("");
}

export function sameMap(a: ChannelMap, b: ChannelMap): boolean {
  return ROLES.every((role) => a[role] === b[role]);
}
