/**
 * Dalla registrazione in volo ai grafici: quali serie, in che unità, con che
 * colore. Puro, senza React.
 */

import type {
  BlackboxDownloadEvent,
  BlackboxStatusEvent,
} from "@/lib/drone/events";

import type { Recording, RecordingAxis } from "../schemas/recording";

export type Axis = "roll" | "pitch" | "yaw";

export const AXES: readonly Axis[] = ["roll", "pitch", "yaw"];

export const AXIS_LABELS: Record<Axis, string> = {
  roll: "Roll",
  pitch: "Pitch",
  yaw: "Yaw",
};

// Il gas che il firmware manda agli ESC va da 0 a THROTTLE_MAX.
export const DSHOT_MAX = 2000;

/** Le serie si colorano sempre in quest'ordine: --series-1, --series-2... */
export type SeriesSlot = 1 | 2 | 3 | 4;

export type Series = { label: string; values: number[]; slot: SeriesSlot };

export type ChartSpec = {
  key: string;
  title: string;
  unit: string;
  decimals: number;
  series: Series[];
  /** Linee tratteggiate a ±limit: il taglio dell'uscita del PID. */
  limit?: number;
  /** Scala fissa invece di quella che segue i dati. */
  range?: [number, number];
};

/** I quattro grafici di un asse, tutti sullo stesso tempo. */
export function axisCharts(recording: Recording, axis: Axis): ChartSpec[] {
  const data = recording[axis];

  return [
    {
      key: "rate",
      title: "Setpoint e gyro",
      unit: "°/s",
      decimals: 0,
      series: [
        { label: "Gyro", values: data.gyro, slot: 1 },
        { label: "Setpoint", values: data.setpoint, slot: 2 },
      ],
    },
    {
      key: "terms",
      title: "P, I, D",
      unit: "",
      decimals: 3,
      series: [
        { label: "P", values: data.p, slot: 1 },
        { label: "I", values: data.i, slot: 2 },
        { label: "D", values: data.d, slot: 3 },
      ],
    },
    {
      key: "output",
      title: "Uscita PID",
      unit: "",
      decimals: 3,
      series: [{ label: "P+I+D", values: pidSum(data), slot: 1 }],
      limit: recording.output_limit,
    },
    {
      key: "motors",
      title: "Motori",
      unit: "DShot",
      decimals: 0,
      series: recording.motors.map((values, m) => ({
        label: `M${m + 1}`,
        values: values.map((value) => Math.round(value * DSHOT_MAX)),
        slot: (m + 1) as SeriesSlot,
      })),
      range: [0, DSHOT_MAX],
    },
    {
      key: "loop",
      title: "Giro di controllo",
      unit: "µs",
      decimals: 0,
      series: [{ label: "Durata", values: controlPeriods(recording), slot: 1 }],
    },
  ];
}

// Oltre il periodo di più del 10%: il loop ha fatto saltare la scadenza.
const LATE_FACTOR = 1.1;

/**
 * µs fra un campione e il precedente: un campione per giro di controllo,
 * quindi è il periodo vero. Il primo non ha un precedente e vale il nominale.
 */
export function controlPeriods(recording: Recording): number[] {
  const nominal = nominalPeriodUs(recording.rate_hz);
  const time = recording.time_s;

  return time.map((t, i) =>
    i === 0 ? nominal : Math.round((t - time[i - 1]) * 1e6)
  );
}

export type LoopTiming = { maxUs: number; late: number };

/** Il giro più lungo e quanti hanno fatto saltare la scadenza. */
export function loopTiming(recording: Recording): LoopTiming {
  const periods = controlPeriods(recording).slice(1);
  const limit = nominalPeriodUs(recording.rate_hz) * LATE_FACTOR;

  return {
    maxUs: periods.length > 0 ? Math.max(...periods) : 0,
    late: periods.filter((period) => period > limit).length,
  };
}

function nominalPeriodUs(rateHz: number): number {
  return rateHz > 0 ? Math.round(1e6 / rateHz) : 0;
}

/** La somma dei termini prima del taglio: si vede quando supera il limite. */
export function pidSum(axis: RecordingAxis): number[] {
  return axis.p.map((p, i) => p + axis.i[i] + axis.d[i]);
}

/** Durata di N campioni, "3.51 s". */
export function formatDuration(samples: number, rateHz: number): string {
  return rateHz > 0 ? `${(samples / rateHz).toFixed(2)} s` : "—";
}

export type DroneRecording =
  | { kind: "unknown" } // il drone non l'ha detto (non collegato)
  | { kind: "none" }
  | { kind: "recording"; id: number }
  | { kind: "stopped"; id: number; duration: string };

/** Cosa c'è nella RAM del drone. */
export function droneRecording(
  status: BlackboxStatusEvent | null
): DroneRecording {
  if (status === null) return { kind: "unknown" };
  if (status.recording) return { kind: "recording", id: status.id };
  if (status.id === 0 || status.samples === 0) return { kind: "none" };

  return {
    kind: "stopped",
    id: status.id,
    duration: formatDuration(status.samples, status.rate_hz),
  };
}

/** 0-1, null senza uno scaricamento. */
export function downloadFraction(
  download: BlackboxDownloadEvent | null
): number | null {
  if (download === null) return null;
  return download.total > 0 ? download.received / download.total : 1;
}

/** Lo scaricamento è finito e la registrazione è quella da caricare. */
export function finishedId(
  download: BlackboxDownloadEvent | null
): number | null {
  return download !== null && download.received === download.total
    ? download.id
    : null;
}
