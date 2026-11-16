import { z } from "zod";

import { apiRequest } from "@/lib/api/client";

const deadbandSchema = z.object({
  // null: il drone non l'ha ancora detto.
  deadband: z.number().int().nullable(),
  yaw_deadband: z.number().int().nullable(),
});

/**
 * Salva la zona morta degli stick nel drone. 409 se il drone non è collegato
 * in binario, 422 se un valore è fuori da 0-100: arrivano come ApiError con il
 * messaggio del backend.
 */
export const deadbandService = {
  set: (deadband: number, yawDeadband: number) =>
    apiRequest("/link/deadband", deadbandSchema, {
      method: "PUT",
      body: { deadband, yaw_deadband: yawDeadband },
    }),
};
