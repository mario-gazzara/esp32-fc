import { z } from "zod";

/**
 * I messaggi del WebSocket /api/ws, uno per evento, distinti dal campo "type".
 * Stessa forma di app/core/schemas/telemetry_schema.py nel backend.
 */

const vector3Schema = z.object({ x: z.number(), y: z.number(), z: z.number() });

export const linkStateSchema = z.object({
  type: z.literal("link"),
  // closed: nessuna porta. text: il drone stampa testo. binary: parla il protocollo.
  mode: z.enum(["closed", "text", "binary"]),
  port: z.string().nullable(),
  firmware: z
    .object({ protocol_version: z.number(), name: z.string() })
    .nullable(),
  error: z.string().nullable(),
});

export const imuEventSchema = z.object({
  type: z.literal("imu"),
  time_us: z.number(),
  accel: vector3Schema, // g
  gyro: vector3Schema, // °/s
});

export const rcEventSchema = z.object({
  type: z.literal("rc"),
  time_us: z.number(),
  channels: z.array(z.number()), // grezzi CRSF: 172-1811, 0 = mai ricevuto
  frames_per_second: z.number(),
});

export const statusEventSchema = z.object({
  type: z.literal("status"),
  imu_reads: z.number(),
  imu_errors: z.number(),
  loop_max_us: z.number(),
  uptime_ms: z.number(),
});

// Una volta al secondo. pin_mv serve a calibrare il partitore.
export const batteryEventSchema = z.object({
  type: z.literal("battery"),
  voltage_mv: z.number(), // batteria, filtrata
  pin_mv: z.number(), // sul pin dell'ADC
});

export const logEventSchema = z.object({
  type: z.literal("log"),
  level: z.enum(["debug", "info", "warning", "error"]),
  text: z.string(),
  // frame: messaggio LOG del protocollo. text: riga stampata in modalità testo.
  source: z.enum(["frame", "text"]),
});

const channelSchema = z.number().int().min(0).max(15); // 0 = CH1

// Su quale canale arriva ogni comando (vedi features/channel-map). Sempre
// sei canali diversi.
export const channelMapSchema = z
  .object({
    roll: channelSchema,
    pitch: channelSchema,
    throttle: channelSchema,
    yaw: channelSchema,
    arm: channelSchema,
    record: channelSchema, // interruttore della registrazione in volo
  })
  .refine((map) => new Set(Object.values(map)).size === 6, {
    message: "Due comandi sullo stesso canale",
  });

// P, I e D (millesimi di motore, tempo in secondi) e rate (°/s con lo stick in
// fondo) di un asse.
const axisTuningSchema = z.object({
  p: z.number().min(0).max(10),
  i: z.number().min(0).max(100),
  d: z.number().min(0).max(0.2),
  rate: z.number().int().min(0).max(2000),
});

// La taratura del PID, vedi features/tuning.
export const tuningSchema = z.object({
  roll: axisTuningSchema,
  pitch: axisTuningSchema,
  yaw: axisTuningSchema,
});

// Le impostazioni salvate nel drone. Il drone le manda a ogni connessione,
// circa una volta al secondo e dopo ogni modifica.
export const configEventSchema = z.object({
  type: z.literal("config"),
  alignment: z.number().int().min(0).max(7), // vedi features/alignment
  deadband: z.number().int().min(0).max(100), // roll e pitch, vedi features/deadband
  yaw_deadband: z.number().int().min(0).max(100),
  channel_map: channelMapSchema,
  tuning: tuningSchema,
});

// La registrazione in volo nella RAM del drone: a ogni cambio.
export const blackboxStatusEventSchema = z.object({
  type: z.literal("blackbox_status"),
  id: z.number().int(), // cambia a ogni registrazione, 0 = ancora nessuna
  samples: z.number().int(),
  capacity: z.number().int(),
  rate_hz: z.number().int(),
  recording: z.boolean(),
});

// Lo scaricamento nel backend: all'inizio, a ogni finestra e alla fine
// (received === total, la registrazione è su GET /api/blackbox).
export const blackboxDownloadEventSchema = z.object({
  type: z.literal("blackbox_download"),
  id: z.number().int(),
  received: z.number().int(),
  total: z.number().int(),
});

export const droneEventSchema = z.discriminatedUnion("type", [
  linkStateSchema,
  imuEventSchema,
  rcEventSchema,
  statusEventSchema,
  batteryEventSchema,
  logEventSchema,
  configEventSchema,
  blackboxStatusEventSchema,
  blackboxDownloadEventSchema,
]);

export type Vector3 = z.infer<typeof vector3Schema>;
export type LinkState = z.infer<typeof linkStateSchema>;
export type ImuEvent = z.infer<typeof imuEventSchema>;
export type RcEvent = z.infer<typeof rcEventSchema>;
export type StatusEvent = z.infer<typeof statusEventSchema>;
export type BatteryEvent = z.infer<typeof batteryEventSchema>;
export type LogEvent = z.infer<typeof logEventSchema>;
export type ChannelMap = z.infer<typeof channelMapSchema>;
export type Tuning = z.infer<typeof tuningSchema>;
export type ConfigEvent = z.infer<typeof configEventSchema>;
export type BlackboxStatusEvent = z.infer<typeof blackboxStatusEventSchema>;
export type BlackboxDownloadEvent = z.infer<typeof blackboxDownloadEventSchema>;
export type DroneEvent = z.infer<typeof droneEventSchema>;
