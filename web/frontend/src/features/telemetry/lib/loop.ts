/**
 * Il loop del firmware gira a 1 kHz: ogni giro ha 1000 µs. Il più lungo
 * dell'ultimo secondo dice quanto margine resta prima di perdere un giro.
 */
export const LOOP_LIMIT_US = 1000;

export type LoopLevel = "ok" | "warn" | "danger";

/** Oltre il 70% del limite conviene guardare, oltre il 90% è un problema. */
export function loopLevel(loopMaxUs: number): LoopLevel {
  const fraction = loopMaxUs / LOOP_LIMIT_US;

  if (fraction >= 0.9) return "danger";
  if (fraction >= 0.7) return "warn";
  return "ok";
}
