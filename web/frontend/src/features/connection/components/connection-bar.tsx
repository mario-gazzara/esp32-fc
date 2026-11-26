"use client";

import { RotateCw } from "lucide-react";
import { useEffect } from "react";

import { Button } from "@/components/ui/button";
import { NativeSelect } from "@/components/ui/native-select";
import { useDrone } from "@/hooks/use-drone";

import { useConnection } from "../hooks/use-connection";
import { connectionStore } from "../lib/connection-store";
import type { Port } from "../schemas/link";
import { LinkPill } from "./link-pill";

/**
 * La parte destra della barra in alto: stato, firmware, porta (USB o WiFi) e
 * Connetti / Disconnetti.
 */
export function ConnectionBar() {
  const socket = useDrone((s) => s.socket);
  const link = useDrone((s) => s.link);
  const { ports, selected, busy, error } = useConnection();

  useEffect(() => {
    // Appena il backend risponde, l'elenco delle porte è quello vero.
    if (socket === "open") {
      void connectionStore.refreshPorts();
    }
  }, [socket]);

  const backendUp = socket === "open";
  const connected = link.mode !== "closed";
  const inUse = ports.find((port) => port.device === link.port);
  const message = error ?? link.error;

  return (
    <div className="flex min-w-0 flex-1 items-center gap-4 px-4">
      <LinkPill />

      <div className="text-muted-foreground flex min-w-0 items-center gap-2 text-xs whitespace-nowrap">
        <span>Firmware</span>
        <span className="text-foreground truncate font-mono">
          {link.firmware?.name ?? "—"}
        </span>
        <span className="border-line-strong rounded border px-[7px] py-px font-mono text-[11px]">
          {link.mode === "binary" && link.firmware
            ? `protocollo v${link.firmware.protocol_version}`
            : link.mode === "text"
              ? "testo"
              : "—"}
        </span>
      </div>

      {message && (
        <span
          role="alert"
          title={message}
          className="text-danger min-w-0 truncate text-xs"
        >
          {message}
        </span>
      )}

      <div className="flex-1" />

      <div className="flex items-center gap-2">
        <label htmlFor="port" className="text-muted-foreground text-xs">
          Porta
        </label>

        {/* Collegati, la porta non si cambia: si mostra quella in uso. */}
        <NativeSelect
          id="port"
          wrapperClassName="w-58"
          value={connected ? (link.port ?? "") : selected}
          disabled={connected || !backendUp || ports.length === 0}
          onChange={(event) => connectionStore.select(event.target.value)}
        >
          {connected ? (
            <option value={link.port ?? ""}>
              {inUse ? portLabel(inUse) : link.port}
            </option>
          ) : (
            <>
              {ports.length === 0 && <option value="">Nessuna porta</option>}
              {ports.map((port) => (
                <option key={port.device} value={port.device}>
                  {portLabel(port)}
                </option>
              ))}
            </>
          )}
        </NativeSelect>

        <Button
          variant="quiet"
          size="icon"
          aria-label="Aggiorna l'elenco delle porte"
          disabled={connected || !backendUp}
          onClick={() => void connectionStore.refreshPorts()}
        >
          <RotateCw />
        </Button>
      </div>

      {connected ? (
        <Button
          variant="outline"
          disabled={busy}
          onClick={() => void connectionStore.disconnect()}
        >
          Disconnetti
        </Button>
      ) : (
        <Button
          disabled={!backendUp || busy || selected === ""}
          onClick={() => void connectionStore.connect()}
        >
          Connetti
        </Button>
      )}
    </div>
  );
}

function portLabel(port: Port): string {
  if (port.kind === "wifi") {
    return `${port.description} (WiFi)`;
  }

  return port.likely_board ? `${port.device} (scheda)` : port.device;
}
