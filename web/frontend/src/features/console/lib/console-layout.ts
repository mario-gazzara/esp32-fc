import { z } from "zod";

/**
 * La console agganciata in basso, come la Cloud Shell di Azure: aperta,
 * ridotta a una barra con l'ultimo messaggio, o chiusa. Modo e altezza
 * restano da una visita all'altra (localStorage).
 */
export type ConsoleMode = "open" | "min" | "closed";

export type ConsoleLayout = { mode: ConsoleMode; height: number };

export const DEFAULT_LAYOUT: ConsoleLayout = { mode: "open", height: 236 };

export const MIN_HEIGHT = 120;
const MAX_HEIGHT = 640;
// Sopra la console devono restare almeno un titolo e una riga di pannelli.
const MAX_VIEWPORT_FRACTION = 0.6;

const STORAGE_KEY = "alphaflight.console";

const layoutSchema = z.object({
  mode: z.enum(["open", "min", "closed"]),
  height: z.number(),
});

/** Un'altezza sensata: né una riga sola, né più della metà abbondante dello schermo. */
export function clampHeight(height: number, viewportHeight?: number): number {
  const max =
    viewportHeight === undefined
      ? MAX_HEIGHT
      : Math.min(MAX_HEIGHT, viewportHeight * MAX_VIEWPORT_FRACTION);

  return Math.round(Math.max(MIN_HEIGHT, Math.min(height, max)));
}

/** Quello salvato in localStorage, o il default se manca o è rovinato. */
export function parseLayout(raw: string | null): ConsoleLayout {
  if (raw === null) return DEFAULT_LAYOUT;

  try {
    const parsed = layoutSchema.safeParse(JSON.parse(raw));
    return parsed.success
      ? { ...parsed.data, height: clampHeight(parsed.data.height) }
      : DEFAULT_LAYOUT;
  } catch {
    return DEFAULT_LAYOUT;
  }
}

class ConsoleLayoutStore {
  // Letto da localStorage la prima volta che serve, solo nel browser.
  private layout: ConsoleLayout | null = null;
  private readonly listeners = new Set<() => void>();

  getSnapshot = (): ConsoleLayout => {
    this.layout ??= load();
    return this.layout;
  };

  getServerSnapshot = (): ConsoleLayout => DEFAULT_LAYOUT;

  subscribe = (listener: () => void): (() => void) => {
    this.listeners.add(listener);
    return () => this.listeners.delete(listener);
  };

  setMode = (mode: ConsoleMode): void => this.set({ mode });

  /** Apre se è chiusa, chiude se è aperta o ridotta. */
  toggle = (): void =>
    this.setMode(this.getSnapshot().mode === "closed" ? "open" : "closed");

  /** Durante il trascinamento `persist` è false: si salva solo alla fine. */
  setHeight = (height: number, persist = true): void =>
    this.set({ height }, persist);

  private set(changes: Partial<ConsoleLayout>, persist = true): void {
    this.layout = { ...this.getSnapshot(), ...changes };

    if (persist) {
      save(this.layout);
    }

    this.listeners.forEach((listener) => listener());
  }
}

function load(): ConsoleLayout {
  try {
    return parseLayout(window.localStorage.getItem(STORAGE_KEY));
  } catch {
    // Niente localStorage (finestra privata, sul server): si usa il default.
    return DEFAULT_LAYOUT;
  }
}

function save(layout: ConsoleLayout): void {
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(layout));
  } catch {
    // Non salvarlo non è grave: alla prossima visita torna il default.
  }
}

export const consoleLayout = new ConsoleLayoutStore();
