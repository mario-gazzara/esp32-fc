/**
 * Stima dell'assetto (come è orientato il drone) da accelerometro e giroscopio,
 * con un filtro di Mahony.
 *
 * - Il giroscopio dice quanto si ruota in ogni istante: integrandolo si segue
 *   ogni movimento, ma il piccolo errore di ogni campione si accumula e
 *   l'orientamento deriva.
 * - L'accelerometro, da fermo, misura la gravità: dice dov'è il "giù" e quindi
 *   rollio e beccheggio, senza derive, ma è disturbato da vibrazioni e
 *   accelerazioni.
 *
 * Il filtro segue il giroscopio e lo corregge piano piano verso la gravità.
 * L'imbardata (yaw) non ha un riferimento (servirebbe un magnetometro): deriva
 * lentamente, e si riazzera con `reset`.
 *
 * Assi del drone FRD, come li manda il firmware: x avanti, y destra, z giù.
 * Angoli positivi secondo la regola della mano destra, come in aeronautica:
 * rollio positivo = lato destro giù, beccheggio positivo = muso su, imbardata
 * positiva = muso verso destra.
 */

import type { Vector3 } from "@/lib/drone/events";

export type Quaternion = { w: number; x: number; y: number; z: number };

export type EulerDegrees = { roll: number; pitch: number; yaw: number };

/**
 * Da dove prende l'orientamento il drone 3D: dall'IMU (AttitudeFilter) o
 * dagli stick della radio (StickAttitude).
 */
export type AttitudeSource = {
  readonly quaternion: Quaternion;
  readonly euler: EulerDegrees;
  /** Imbardata di nuovo a zero. */
  reset(): void;
};

export type ImuSample = {
  timeUs: number;
  accel: Vector3; // g
  gyro: Vector3; // °/s
};

/**
 * Quanto in fretta si corregge verso la gravità. Più alto: segue prima
 * l'accelerometro (e le sue vibrazioni). Più basso: si fida di più del
 * giroscopio (e della sua deriva).
 */
const DEFAULT_GAIN = 1.0;

// Oltre questo intervallo tra due campioni (stream fermo, connessione persa)
// non si integra: un salto di secondi darebbe una rotazione assurda.
const MAX_DT_S = 0.5;

// L'accelerometro misura la sola gravità solo se il modulo è vicino a 1 g:
// fuori da questa fascia il drone sta accelerando e la correzione si salta.
const MIN_GRAVITY_G = 0.8;
const MAX_GRAVITY_G = 1.2;

const DEG_TO_RAD = Math.PI / 180;
const RAD_TO_DEG = 180 / Math.PI;

const IDENTITY: Quaternion = { w: 1, x: 0, y: 0, z: 0 };

export class AttitudeFilter {
  private q: Quaternion = IDENTITY;
  private lastTimeUs: number | null = null;
  private lastAccel: Vector3 | null = null;

  constructor(private readonly gain = DEFAULT_GAIN) {}

  get quaternion(): Quaternion {
    return this.q;
  }

  get euler(): EulerDegrees {
    return toEulerDegrees(this.q);
  }

  update(sample: ImuSample): void {
    this.lastAccel = sample.accel;

    if (this.lastTimeUs === null) {
      // Primo campione: partiamo già inclinati come dice la gravità.
      this.q = levelFromGravity(sample.accel);
      this.lastTimeUs = sample.timeUs;
      return;
    }

    // micros() del drone è un intero a 32 bit e riparte da zero ogni ~71
    // minuti: la differenza "modulo 2^32" resta giusta anche a cavallo.
    const dt = ((sample.timeUs - this.lastTimeUs) >>> 0) / 1e6;
    this.lastTimeUs = sample.timeUs;

    if (dt <= 0 || dt > MAX_DT_S) {
      return;
    }

    const rate = this.correctedRate(sample);
    this.q = integrate(this.q, rate, dt);
  }

  /** Imbardata a zero, rollio e beccheggio dall'ultima lettura dell'accelerometro. */
  reset(): void {
    this.q = this.lastAccel ? levelFromGravity(this.lastAccel) : IDENTITY;
  }

  private correctedRate(sample: ImuSample): Vector3 {
    const rate = {
      x: sample.gyro.x * DEG_TO_RAD,
      y: sample.gyro.y * DEG_TO_RAD,
      z: sample.gyro.z * DEG_TO_RAD,
    };

    const { x: ax, y: ay, z: az } = sample.accel;
    const norm = Math.hypot(ax, ay, az);

    if (norm < MIN_GRAVITY_G || norm > MAX_GRAVITY_G) {
      return rate;
    }

    // Dove dovrebbe essere il "giù" secondo l'orientamento stimato...
    const { w, x, y, z } = this.q;
    const vx = 2 * (x * z - w * y);
    const vy = 2 * (w * x + y * z);
    const vz = w * w - x * x - y * y + z * z;

    // ...e dove lo vede l'accelerometro. Da fermo misura la spinta che lo
    // tiene su, cioè l'opposto della gravità: il "giù" è -accel. Il prodotto
    // vettoriale è l'asse (e la misura) della rotazione che li allinea: la si
    // aggiunge al gyro.
    const mx = -ax / norm;
    const my = -ay / norm;
    const mz = -az / norm;

    return {
      x: rate.x + this.gain * (my * vz - mz * vy),
      y: rate.y + this.gain * (mz * vx - mx * vz),
      z: rate.z + this.gain * (mx * vy - my * vx),
    };
  }
}

/** Angoli in gradi (rollio, beccheggio, imbardata), più facili da leggere. */
export function toEulerDegrees({ w, x, y, z }: Quaternion): EulerDegrees {
  const sinPitch = Math.max(-1, Math.min(1, 2 * (w * y - z * x)));

  return {
    roll: Math.atan2(2 * (w * x + y * z), 1 - 2 * (x * x + y * y)) * RAD_TO_DEG,
    pitch: Math.asin(sinPitch) * RAD_TO_DEG,
    yaw: Math.atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z)) * RAD_TO_DEG,
  };
}

function levelFromGravity({ x, y, z }: Vector3): Quaternion {
  // Accelerometro a zero (nessuna misura): non si sa dov'è il giù.
  if (x === 0 && y === 0 && z === 0) {
    return IDENTITY;
  }

  // In piano l'accelerometro segna (0, 0, -1): z giù, e il "su" è -z.
  const roll = Math.atan2(-y, -z);
  const pitch = Math.atan2(x, Math.hypot(y, z));

  const cr = Math.cos(roll / 2);
  const sr = Math.sin(roll / 2);
  const cp = Math.cos(pitch / 2);
  const sp = Math.sin(pitch / 2);

  // Imbardata zero: rotazione di beccheggio seguita da quella di rollio.
  return { w: cr * cp, x: sr * cp, y: cr * sp, z: -sr * sp };
}

function integrate(q: Quaternion, rate: Vector3, dt: number): Quaternion {
  // Derivata del quaternione: q' = ½ · q ⊗ (0, ω)
  const h = 0.5 * dt;
  const next = {
    w: q.w - h * (q.x * rate.x + q.y * rate.y + q.z * rate.z),
    x: q.x + h * (q.w * rate.x + q.y * rate.z - q.z * rate.y),
    y: q.y + h * (q.w * rate.y - q.x * rate.z + q.z * rate.x),
    z: q.z + h * (q.w * rate.z + q.x * rate.y - q.y * rate.x),
  };

  // Con i passi discreti la lunghezza scivola via da 1: la si rimette a posto.
  const norm = Math.hypot(next.w, next.x, next.y, next.z);
  return {
    w: next.w / norm,
    x: next.x / norm,
    y: next.y / norm,
    z: next.z / norm,
  };
}
