"use client";

import { useSyncExternalStore } from "react";

import { type ConnectionState, connectionStore } from "../lib/connection-store";

/** Porte, porta scelta ed esito dell'ultima azione sul collegamento. */
export function useConnection(): ConnectionState {
  return useSyncExternalStore(
    connectionStore.subscribe,
    connectionStore.getSnapshot,
    connectionStore.getServerSnapshot
  );
}
