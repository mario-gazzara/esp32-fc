import { z } from "zod";

/**
 * Ogni quanto il drone manda IMU e canali al configurator (0 = spento). Sta
 * qui e non nella feature del collegamento perché lo leggono anche i pannelli
 * della telemetria (il chip "IMU 100 Hz", "Invio al configurator").
 */
export const streamsSchema = z.object({
  imu_hz: z.number(),
  rc_hz: z.number(),
});

export type Streams = z.infer<typeof streamsSchema>;
