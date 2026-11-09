"use client";

import { useDrone } from "@/hooks/use-drone";
import { cn } from "@/lib/utils";

import { linkStatus } from "../lib/link-status";

/** In che stato è il collegamento, in una parola con il pallino colorato. */
export function LinkPill() {
  const socket = useDrone((s) => s.socket);
  const link = useDrone((s) => s.link);
  const status = linkStatus(socket, link);

  return (
    <div
      role="status"
      className="border-line-strong bg-pill flex h-7 flex-none items-center gap-2 rounded-full border px-3 text-[13px] whitespace-nowrap"
    >
      <span className={cn("size-2 rounded-full", status.dot)} />
      <span className="font-medium">{status.label}</span>
    </div>
  );
}

/** Pallino e parola breve, per la barra di stato in basso. */
export function LinkShortStatus() {
  const socket = useDrone((s) => s.socket);
  const link = useDrone((s) => s.link);
  const status = linkStatus(socket, link);

  return (
    <span className="flex items-center gap-1.5">
      <span className={cn("size-2 rounded-full", status.dot)} />
      {status.short}
    </span>
  );
}
