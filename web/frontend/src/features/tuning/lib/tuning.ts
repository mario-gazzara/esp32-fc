/**
 * La taratura del PID: per ogni asse P, I e D in millesimi di motore (tempo in
 * secondi) e il max rate, i °/s che chiedi con lo stick tutto da una parte.
 */

import type { Tuning } from "@/lib/drone/events";

export const RATE_MAX = 2000;

export const AXES = ["roll", "pitch", "yaw"] as const;

export type Axis = (typeof AXES)[number];

export const AXIS_LABELS: Record<Axis, string> = {
  roll: "Roll",
  pitch: "Pitch",
  yaw: "Yaw",
};

/** I campi di un asse, nell'ordine delle colonne. */
export const FIELDS = ["p", "i", "d", "rate"] as const;

export type Field = (typeof FIELDS)[number];

export const FIELD_MAX: Record<Field, number> = {
  p: 10,
  i: 100,
  d: 0.2,
  rate: RATE_MAX,
};

/** Il testo dei campi, così come l'utente lo sta scrivendo. */
export type TuningDraft = Record<Axis, Record<Field, string>>;

/** Un intero da 0 a max, altrimenti null. */
export function parseWhole(text: string, max: number): number | null {
  if (!/^\d+$/.test(text.trim())) return null;
  const value = Number(text);
  return value <= max ? value : null;
}

/** Un numero con o senza decimali da 0 a max, altrimenti null. */
export function parseDecimal(text: string, max: number): number | null {
  if (!/^(\d+\.?\d*|\.\d+)$/.test(text.trim())) return null;
  const value = Number(text);
  return value <= max ? value : null;
}

/** Il testo di un campo: rate intero, P, I e D anche con decimali. */
export function parseField(field: Field, text: string): number | null {
  const parse = field === "rate" ? parseWhole : parseDecimal;
  return parse(text, FIELD_MAX[field]);
}

/** I campi pieni con i valori del drone, vuoti se non li ha ancora detti. */
export function draftOf(tuning: Tuning | null): TuningDraft {
  const axis = (a: Axis) => {
    const text = (field: Field) =>
      tuning === null ? "" : String(tuning[a][field]);
    return { p: text("p"), i: text("i"), d: text("d"), rate: text("rate") };
  };

  return { roll: axis("roll"), pitch: axis("pitch"), yaw: axis("yaw") };
}

/** La taratura scritta nei campi, o null se un campo non è valido. */
export function parseDraft(draft: TuningDraft): Tuning | null {
  const axis = (a: Axis) => {
    const value = (field: Field) => parseField(field, draft[a][field]);
    const [p, i, d, rate] = FIELDS.map(value);

    if (p == null || i == null || d == null || rate == null) return null;
    return { p, i, d, rate };
  };

  const roll = axis("roll");
  const pitch = axis("pitch");
  const yaw = axis("yaw");

  if (roll === null || pitch === null || yaw === null) return null;
  return { roll, pitch, yaw };
}

export function sameTuning(a: Tuning, b: Tuning): boolean {
  return AXES.every((axis) =>
    FIELDS.every((field) => a[axis][field] === b[axis][field])
  );
}

/** Il fondo scala del grafico dei rates: il più alto, arrotondato a 100 °/s. */
export function chartTop(rates: readonly (number | null)[]): number {
  const highest = Math.max(0, ...rates.map((rate) => rate ?? 0));
  return Math.max(100, Math.ceil(highest / 100) * 100);
}
