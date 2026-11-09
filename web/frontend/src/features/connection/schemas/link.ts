import { z } from "zod";

export const portSchema = z.object({
  device: z.string(),
  description: z.string(),
  // Il chip USB è uno di quelli delle schede ESP32 (CP210x, CH340, ...).
  likely_board: z.boolean(),
});

export type Port = z.infer<typeof portSchema>;
