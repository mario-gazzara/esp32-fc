/**
 * La media del gyro sull'ultimo secondo. Da fermo dovrebbe essere 0: quello
 * che resta è l'errore dello zero, anche se il drone dondola sul perno.
 */

import type { ImuEvent } from "@/lib/drone/events";

type Gyro = ImuEvent["gyro"];

export const AVERAGE_WINDOW_US = 1_000_000;

export class GyroAverage {
  private samples: { timeUs: number; gyro: Gyro }[] = [];

  push(timeUs: number, gyro: Gyro): void {
    const last = this.samples.at(-1);

    // Il tempo che torna indietro: il drone si è riavviato.
    if (last !== undefined && timeUs < last.timeUs) this.samples = [];

    this.samples.push({ timeUs, gyro });
    const oldest = timeUs - AVERAGE_WINDOW_US;
    while (this.samples[0].timeUs < oldest) this.samples.shift();
  }

  /** null finché non arriva un campione. */
  mean(): Gyro | null {
    const count = this.samples.length;
    if (count === 0) return null;

    const sum = { x: 0, y: 0, z: 0 };
    for (const { gyro } of this.samples) {
      sum.x += gyro.x;
      sum.y += gyro.y;
      sum.z += gyro.z;
    }
    return { x: sum.x / count, y: sum.y / count, z: sum.z / count };
  }
}

/** I log del drone che parlano della calibrazione del gyro. */
export function isCalibrationLog(text: string): boolean {
  return /^(Calibrazione gyro|Offset gyro)/.test(text);
}
