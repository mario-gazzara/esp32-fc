import { createEnv } from "@t3-oss/env-nextjs";
import { z } from "zod";

/**
 * Variabili d'ambiente validate. Una chiave sbagliata ferma l'avvio con il suo
 * nome, invece di far fallire più tardi una pagina a caso.
 *
 * NEXT_PUBLIC_*: finiscono nel codice del browser, che parla direttamente con
 * il backend (REST e WebSocket).
 */
export const env = createEnv({
  client: {
    NEXT_PUBLIC_BACKEND_URL: z.url().default("http://localhost:8200"),
  },
  runtimeEnv: {
    NEXT_PUBLIC_BACKEND_URL: process.env.NEXT_PUBLIC_BACKEND_URL,
  },
  emptyStringAsUndefined: true,
});
