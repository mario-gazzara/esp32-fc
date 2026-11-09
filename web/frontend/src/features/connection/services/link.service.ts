import { z } from "zod";

import { apiRequest } from "@/lib/api/client";
import { linkStateSchema } from "@/lib/drone/events";
import { type Streams, streamsSchema } from "@/lib/drone/streams";

import { portSchema } from "../schemas/link";

/** Le azioni sul collegamento: porte, connetti, disconnetti, frequenze. */
export const linkService = {
  listPorts: () => apiRequest("/ports", z.array(portSchema)),

  connect: (port: string) =>
    apiRequest("/link", linkStateSchema, { method: "POST", body: { port } }),

  disconnect: () => apiRequest("/link", linkStateSchema, { method: "DELETE" }),

  getStreams: () => apiRequest("/link/streams", streamsSchema),

  setStreams: (streams: Streams) =>
    apiRequest("/link/streams", streamsSchema, {
      method: "PUT",
      body: streams,
    }),
};
