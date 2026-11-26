"use client";

import { Button } from "@/components/ui/button";
import { Logo } from "@/components/ui/logo";
import { useDrone } from "@/hooks/use-drone";
import { retryDroneSocket } from "@/lib/drone/drone-socket";
import { cn } from "@/lib/utils";

import { useConnection } from "../hooks/use-connection";
import { connectionStore } from "../lib/connection-store";
import { linkStatus } from "../lib/link-status";

/**
 * Senza drone (o senza backend) i pannelli resterebbero pieni di trattini:
 * li lasciamo intravedere, spenti, e al centro diciamo cosa fare.
 */
export function LinkGate({ children }: { children: React.ReactNode }) {
  const socket = useDrone((s) => s.socket);
  const link = useDrone((s) => s.link);
  const { kind } = linkStatus(socket, link);
  const gated = kind === "disconnected" || kind === "backend";

  return (
    <div className="relative flex min-h-0 flex-1 flex-col">
      <div
        aria-hidden={gated}
        inert={gated}
        className={cn(
          "flex min-h-0 flex-1 flex-col transition-opacity duration-300",
          gated && "pointer-events-none opacity-35"
        )}
      >
        {children}
      </div>

      {gated && <EmptyCard backend={kind === "backend"} />}
    </div>
  );
}

function EmptyCard({ backend }: { backend: boolean }) {
  const { selected, busy } = useConnection();

  return (
    // Compare con un attimo di ritardo: al caricamento il backend risponde in
    // pochi millisecondi e la scheda non deve lampeggiare.
    <div className="animate-in fill-mode-backwards fade-in absolute inset-0 flex items-center justify-center p-4 delay-300 duration-300">
      <div className="border-line-strong bg-panel flex w-110 max-w-full flex-col items-center gap-3.5 rounded-[10px] border p-8 text-center shadow-[0_16px_48px_rgba(0,0,0,0.55)]">
        <Logo size={56} muted />

        <h2 className="text-lg font-semibold">
          {backend ? "Il backend non risponde" : "Nessun drone collegato"}
        </h2>

        <p className="text-subtle max-w-85 text-[13px] text-pretty">
          {backend
            ? "Il servizio locale della porta seriale non è raggiungibile."
            : "Scegli una porta USB o WiFi in alto."}
        </p>

        <div className="mt-1 flex gap-2">
          {backend ? (
            <Button size="lg" onClick={retryDroneSocket}>
              Riprova
            </Button>
          ) : (
            <Button
              size="lg"
              disabled={busy || selected === ""}
              onClick={() => void connectionStore.connect()}
            >
              Connetti
            </Button>
          )}
        </div>

        {backend && (
          <span className="text-muted-foreground text-xs">
            Nuovo tentativo automatico ogni secondo
          </span>
        )}
      </div>
    </div>
  );
}
