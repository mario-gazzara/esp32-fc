/**
 * Come è montato il chip dell'IMU sul drone, in un numero da 0 a 7 salvato
 * nella flash dell'ESP32. Il firmware lo usa per girare gli assi del chip
 * negli assi del drone (x avanti, y destra, z giù).
 *
 * - bit 0-1: dove punta la freccia X stampata sul chip, rispetto al muso
 * - bit 2: chip capovolto (i componenti guardano in giù)
 */

/** Dove punta la freccia X del chip, nell'ordine dei bit 0-1. */
export const ARROWS = ["forward", "right", "back", "left"] as const;

export type Arrow = (typeof ARROWS)[number];

export type Alignment = { arrow: Arrow; upsideDown: boolean };

export const ARROW_LABELS: Record<Arrow, string> = {
  forward: "Avanti",
  right: "Destra",
  back: "Dietro",
  left: "Sinistra",
};

const UPSIDE_DOWN = 0b100;

export function decodeAlignment(value: number): Alignment {
  return {
    arrow: ARROWS[value & 0b11],
    upsideDown: (value & UPSIDE_DOWN) !== 0,
  };
}

export function encodeAlignment({ arrow, upsideDown }: Alignment): number {
  return ARROWS.indexOf(arrow) | (upsideDown ? UPSIDE_DOWN : 0);
}

/** In parole: "X verso sinistra, faccia in su". */
export function describeAlignment(value: number): string {
  const { arrow, upsideDown } = decodeAlignment(value);
  const where =
    arrow === "forward" || arrow === "back"
      ? ARROW_LABELS[arrow].toLowerCase()
      : `verso ${ARROW_LABELS[arrow].toLowerCase()}`;

  return `X ${where}, ${upsideDown ? "capovolto" : "faccia in su"}`;
}
