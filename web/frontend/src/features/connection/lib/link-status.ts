import type { SocketState } from "@/lib/drone/drone-store";
import type { LinkState } from "@/lib/drone/events";

/** I quattro stati che l'interfaccia distingue, dal più al meno vivo. */
export type LinkKind = "connected" | "text" | "disconnected" | "backend";

export type LinkStatus = {
  kind: LinkKind;
  /** Per la pillola in alto. */
  label: string;
  /** Per la barra di stato in basso. */
  short: string;
  /** Classe Tailwind del pallino colorato. */
  dot: string;
};

/** Come sta il collegamento, a parole e a colori. */
export function linkStatus(socket: SocketState, link: LinkState): LinkStatus {
  // Il WebSocket "in connessione" vuol dire che il backend non ha ancora
  // risposto: per chi guarda è come spento (ci riprova da solo ogni secondo).
  if (socket !== "open") {
    return {
      kind: "backend",
      label: "Backend spento",
      short: "Backend spento",
      dot: "bg-danger",
    };
  }

  switch (link.mode) {
    case "binary":
      return {
        kind: "connected",
        label: "Collegato",
        short: link.firmware
          ? `Binario v${link.firmware.protocol_version}`
          : "Binario",
        dot: "bg-ok",
      };
    case "text":
      return {
        kind: "text",
        label: "Modalità testo",
        short: "Testo",
        dot: "bg-data",
      };
    case "closed":
      return {
        kind: "disconnected",
        label: "Disconnesso",
        short: "Disconnesso",
        dot: "bg-muted-foreground",
      };
  }
}
