import { apiRequest } from "@/lib/api/client";
import { type Tuning, tuningSchema } from "@/lib/drone/events";

/**
 * Salva PID e rate di ogni asse nel drone. 409 se il drone non è collegato in
 * binario, 422 se un valore è fuori scala: arrivano come ApiError con il
 * messaggio del backend.
 */
export const tuningService = {
  set: (tuning: Tuning) =>
    apiRequest("/link/tuning", tuningSchema, { method: "PUT", body: tuning }),
};
