/**
 * Un assetto finto, comandato dagli stick della radio: serve a vedere il
 * drone 3D muoversi con la radio, prima che il drone voli davvero.
 *
 * Funziona come la modalità "angle" di un flight controller:
 *
 * - rollio e beccheggio: la posizione dello stick è l'inclinazione. Stick al
 *   centro = drone in piano, stick in fondo = MAX_ANGLE_DEG;
 * - imbardata: lo stick è una velocità di rotazione. Al centro il muso resta
 *   dov'è, spostato gira, tanto più in fretta quanto più è spostato.
 *
 * Stesse convenzioni di AttitudeFilter (assi FRD, angoli aeronautici): stick
 * del beccheggio in avanti = muso giù, cioè beccheggio negativo.
 */

import { DEFAULT_CHANNEL_MAP } from "@/lib/drone/channel-map";
import type { ChannelMap } from "@/lib/drone/events";

import { type EulerDegrees, type Quaternion, toEulerDegrees } from "./attitude";

/** Inclinazione massima con lo stick in fondo, come l'angle limit di Betaflight. */
export const MAX_ANGLE_DEG = 45;

/** Velocità di imbardata con lo stick in fondo. */
export const MAX_YAW_RATE_DPS = 200;

// Grezzi CRSF: 172-1811, 992 al centro.
const CRSF_CENTER = 992;
const CRSF_HALF_RANGE = 1811 - CRSF_CENTER;

// Gli stick al centro non tornano mai esattamente a 992: sotto questa
// frazione li consideriamo fermi, se no l'imbardata deriverebbe da sola.
const DEADBAND = 0.02;

// Quanto in fretta il drone raggiunge l'inclinazione chiesta (costante di
// tempo, in secondi): un movimento morbido, come farebbe il PID.
const SMOOTHING_S = 0.08;

// Come in AttitudeFilter: oltre questo intervallo (stream fermo) non si
// integra, se no l'imbardata farebbe un salto.
const MAX_DT_S = 0.5;

const DEG_TO_RAD = Math.PI / 180;

export type StickSample = {
  timeUs: number;
  channels: readonly number[]; // grezzi CRSF
  map?: ChannelMap; // AETR se manca
};

/** Gli stick da -1 a 1 (destra e avanti positivi), o null se mancano. */
export type Sticks = { roll: number; pitch: number; yaw: number };

export function sticksFromChannels(
  channels: readonly number[],
  map: ChannelMap = DEFAULT_CHANNEL_MAP
): Sticks | null {
  const roll = channels[map.roll] ?? 0;
  const pitch = channels[map.pitch] ?? 0;
  const yaw = channels[map.yaw] ?? 0;

  // 0 = canale mai ricevuto.
  if (roll === 0 || pitch === 0 || yaw === 0) {
    return null;
  }

  return {
    roll: normalize(roll),
    pitch: normalize(pitch),
    yaw: normalize(yaw),
  };
}

export class StickAttitude {
  private roll = 0;
  private pitch = 0;
  private yaw = 0;
  private lastTimeUs: number | null = null;

  get quaternion(): Quaternion {
    return fromEulerDegrees({
      roll: this.roll,
      pitch: this.pitch,
      yaw: this.yaw,
    });
  }

  get euler(): EulerDegrees {
    return toEulerDegrees(this.quaternion);
  }

  update(sample: StickSample): void {
    const sticks = sticksFromChannels(sample.channels, sample.map);

    if (sticks === null) {
      return;
    }

    const targetRoll = sticks.roll * MAX_ANGLE_DEG;
    const targetPitch = -sticks.pitch * MAX_ANGLE_DEG;

    if (this.lastTimeUs === null) {
      // Primo pacchetto: partiamo già dove dicono gli stick.
      this.roll = targetRoll;
      this.pitch = targetPitch;
      this.lastTimeUs = sample.timeUs;
      return;
    }

    // Come per l'IMU: micros() del drone riparte da zero ogni ~71 minuti.
    const dt = ((sample.timeUs - this.lastTimeUs) >>> 0) / 1e6;
    this.lastTimeUs = sample.timeUs;

    if (dt <= 0 || dt > MAX_DT_S) {
      return;
    }

    const follow = 1 - Math.exp(-dt / SMOOTHING_S);
    this.roll += (targetRoll - this.roll) * follow;
    this.pitch += (targetPitch - this.pitch) * follow;
    this.yaw = wrapDegrees(this.yaw + sticks.yaw * MAX_YAW_RATE_DPS * dt);
  }

  /** Muso di nuovo davanti. Rollio e beccheggio li decidono gli stick. */
  reset(): void {
    this.yaw = 0;
  }
}

function normalize(raw: number): number {
  const value = Math.max(
    -1,
    Math.min(1, (raw - CRSF_CENTER) / CRSF_HALF_RANGE)
  );
  return Math.abs(value) < DEADBAND ? 0 : value;
}

function wrapDegrees(degrees: number): number {
  return ((((degrees + 180) % 360) + 360) % 360) - 180;
}

/** Da angoli (imbardata, poi beccheggio, poi rollio) a quaternione. */
export function fromEulerDegrees({
  roll,
  pitch,
  yaw,
}: EulerDegrees): Quaternion {
  const cr = Math.cos((roll * DEG_TO_RAD) / 2);
  const sr = Math.sin((roll * DEG_TO_RAD) / 2);
  const cp = Math.cos((pitch * DEG_TO_RAD) / 2);
  const sp = Math.sin((pitch * DEG_TO_RAD) / 2);
  const cy = Math.cos((yaw * DEG_TO_RAD) / 2);
  const sy = Math.sin((yaw * DEG_TO_RAD) / 2);

  return {
    w: cr * cp * cy + sr * sp * sy,
    x: sr * cp * cy - cr * sp * sy,
    y: cr * sp * cy + sr * cp * sy,
    z: cr * cp * sy - sr * sp * cy,
  };
}
