import type { z } from "zod";

import { env } from "@/env";

/** Una risposta di errore del backend: `{"error": {"code", "message"}}`. */
export class ApiError extends Error {
  constructor(
    readonly status: number,
    readonly code: string,
    message: string
  ) {
    super(message);
    this.name = "ApiError";
  }
}

type RequestOptions = {
  method?: "GET" | "POST" | "PUT" | "DELETE";
  body?: unknown;
};

/**
 * Chiama il backend e valida la risposta con lo schema: se il backend cambia
 * formato, l'errore arriva qui con il nome del campo, non in un componente.
 */
export async function apiRequest<T>(
  path: string,
  schema: z.ZodType<T>,
  { method = "GET", body }: RequestOptions = {}
): Promise<T> {
  const response = await fetch(`${env.NEXT_PUBLIC_BACKEND_URL}/api${path}`, {
    method,
    headers:
      body === undefined ? undefined : { "Content-Type": "application/json" },
    body: body === undefined ? undefined : JSON.stringify(body),
  });

  const payload: unknown = await response.json().catch(() => null);

  if (!response.ok) {
    throw toApiError(response.status, payload);
  }

  return schema.parse(payload);
}

/** L'URL del WebSocket, sullo stesso host del backend. */
export function socketUrl(path: string): string {
  return `${env.NEXT_PUBLIC_BACKEND_URL.replace(/^http/, "ws")}/api${path}`;
}

function toApiError(status: number, payload: unknown): ApiError {
  const error = (payload as { error?: { code?: string; message?: string } })
    ?.error;

  return new ApiError(
    status,
    error?.code ?? "http_error",
    error?.message ?? `Il backend ha risposto ${status}`
  );
}
