import { z } from "zod";

export const portSchema = z.object({
  // Quello che si manda a Connetti: /dev/cu.usbserial-0001 o
  // socket://alphaflight.local:5760.
  device: z.string(),
  description: z.string(),
  kind: z.enum(["usb", "wifi"]),
  // Una scheda ESP32: il chip USB è uno dei loro (CP210x, CH340, ...), o è
  // il drone sul WiFi.
  likely_board: z.boolean(),
});

export type Port = z.infer<typeof portSchema>;
