import { z } from "zod";

import { apiRequest } from "@/lib/api/client";

const motorDirectionSchema = z.object({
  motor: z.number().int(),
  reversed: z.boolean(),
});

/**
 * Manda il verso di un motore (0-3 = M1-M4). 409 se il drone non è collegato
 * in binario. Il drone lo salva nell'ESC solo da disarmato: l'esito arriva
 * nella console.
 */
export const motorsService = {
  setDirection: (motor: number, reversed: boolean) =>
    apiRequest(`/link/motors/${motor}/direction`, motorDirectionSchema, {
      method: "PUT",
      body: { reversed },
    }),
};
