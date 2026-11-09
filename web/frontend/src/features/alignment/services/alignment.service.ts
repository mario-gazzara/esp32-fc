import { z } from "zod";

import { apiRequest } from "@/lib/api/client";

const alignmentSchema = z.object({
  // null: il drone non l'ha ancora detto.
  alignment: z.number().int().nullable(),
});

/**
 * Salva l'allineamento nel drone. 409 se il drone non è collegato in binario,
 * 422 se il valore è fuori da 0-7: arrivano come ApiError con il messaggio
 * del backend.
 */
export const alignmentService = {
  set: (alignment: number) =>
    apiRequest("/link/alignment", alignmentSchema, {
      method: "PUT",
      body: { alignment },
    }),
};
