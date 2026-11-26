import { z } from "zod";

/**
 * GET /api/blackbox: l'ultima registrazione scaricata, a colonne (una lista
 * per serie, tutte lunghe quanto time_s). Stessa forma di
 * app/core/schemas/blackbox_schema.py nel backend.
 */

const seriesSchema = z.array(z.number());

const axisSchema = z.object({
  setpoint: seriesSchema, // °/s chiesti dagli stick
  gyro: seriesSchema, // °/s misurati
  // Termini del PID in frazione di motore; la somma, tagliata a
  // ±output_limit, va al mixer.
  p: seriesSchema,
  i: seriesSchema,
  d: seriesSchema,
});

export const recordingSchema = z.object({
  id: z.number().int(),
  rate_hz: z.number().int(),
  output_limit: z.number(),
  time_s: seriesSchema, // dal primo campione
  roll: axisSchema,
  pitch: axisSchema,
  yaw: axisSchema,
  motors: z.array(seriesSchema).length(4), // M1-M4, gas agli ESC 0-1
});

export const blackboxSchema = z.object({
  recording: recordingSchema.nullable(), // null: ancora nessuna scaricata
});

export type RecordingAxis = z.infer<typeof axisSchema>;
export type Recording = z.infer<typeof recordingSchema>;
