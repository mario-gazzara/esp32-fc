import { ApiError } from "@/lib/api/client";

import type { Port } from "../schemas/link";
import { linkService } from "../services/link.service";

export type ConnectionState = {
  ports: readonly Port[];
  /** La porta scelta nel menu: la usano sia la barra in alto che "Connetti". */
  selected: string;
  busy: boolean;
  error: string | null;
};

const INITIAL: ConnectionState = {
  ports: [],
  selected: "",
  busy: false,
  error: null,
};

/**
 * Porte e azioni del collegamento, fuori da React: la barra in alto e
 * l'invito a collegarsi al centro della pagina devono vedere la stessa scelta.
 */
class ConnectionStore {
  private state = INITIAL;
  private readonly listeners = new Set<() => void>();

  getSnapshot = (): ConnectionState => this.state;

  getServerSnapshot = (): ConnectionState => INITIAL;

  subscribe = (listener: () => void): (() => void) => {
    this.listeners.add(listener);
    return () => this.listeners.delete(listener);
  };

  select = (device: string): void => this.set({ selected: device });

  refreshPorts = async (): Promise<void> => {
    let ports: Port[] = [];

    try {
      ports = await linkService.listPorts();
    } catch {
      // Backend spento: lo dice già la pillola, qui basta l'elenco vuoto.
    }

    // Le porte che sembrano una scheda arrivano per prime: se quella scelta
    // è sparita (cavo staccato) si passa alla prima.
    const keep = ports.some((port) => port.device === this.state.selected);
    this.set({
      ports,
      selected: keep ? this.state.selected : (ports[0]?.device ?? ""),
    });
  };

  connect = (): Promise<void> => {
    const port = this.state.selected;
    return this.run(() => linkService.connect(port));
  };

  disconnect = (): Promise<void> => this.run(linkService.disconnect);

  private async run(action: () => Promise<unknown>): Promise<void> {
    this.set({ busy: true, error: null });

    try {
      await action();
      this.set({ busy: false });
    } catch (cause) {
      this.set({
        busy: false,
        error: cause instanceof ApiError ? cause.message : String(cause),
      });
    }
  }

  private set(changes: Partial<ConnectionState>): void {
    this.state = { ...this.state, ...changes };
    this.listeners.forEach((listener) => listener());
  }
}

export const connectionStore = new ConnectionStore();
