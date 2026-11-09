import { socketUrl } from "@/lib/api/client";
import type { DroneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

const RETRY_MS = 1000;

// Il socket aperto in questo momento (ce n'è uno per pagina): serve a
// "Riprova", che non vuole aspettare il prossimo tentativo automatico.
let retryNow: (() => void) | null = null;

/**
 * Apre il WebSocket del backend e passa ogni evento allo store. Se il backend
 * non risponde (spento, riavviato) riprova ogni secondo. Restituisce la
 * funzione che chiude tutto.
 */
export function connectDroneSocket(
  store: DroneStore,
  url: string = socketUrl("/ws"),
  retryMs: number = RETRY_MS
): () => void {
  let socket: WebSocket | null = null;
  let retry: ReturnType<typeof setTimeout> | undefined;
  let stopped = false;

  const open = () => {
    store.setSocket("connecting");
    socket = new WebSocket(url);

    socket.onopen = () => store.setSocket("open");

    socket.onmessage = (message: MessageEvent<string>) => {
      const event = parseEvent(message.data);

      if (event !== null) {
        store.dispatch(event);
      }
    };

    socket.onclose = () => {
      store.setSocket("closed");

      if (!stopped) {
        retry = setTimeout(open, retryMs);
      }
    };
  };

  open();

  retryNow = () => {
    // Solo se è chiuso e sta aspettando: un tentativo in corso si lascia finire.
    if (!stopped && socket?.readyState === WebSocket.CLOSED) {
      clearTimeout(retry);
      open();
    }
  };

  return () => {
    stopped = true;
    retryNow = null;
    clearTimeout(retry);
    socket?.close();
  };
}

/** Riprova subito a collegarsi al backend, senza aspettare il secondo. */
export function retryDroneSocket(): void {
  retryNow?.();
}

function parseEvent(data: string) {
  let json: unknown;

  try {
    json = JSON.parse(data);
  } catch {
    return null;
  }

  const parsed = droneEventSchema.safeParse(json);

  // Un tipo che non conosciamo (backend più nuovo) si ignora, come nel firmware.
  return parsed.success ? parsed.data : null;
}
