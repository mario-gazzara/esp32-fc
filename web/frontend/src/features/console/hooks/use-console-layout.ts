"use client";

import { useSyncExternalStore } from "react";

import { type ConsoleLayout, consoleLayout } from "../lib/console-layout";

/** Modo (aperta, ridotta, chiusa) e altezza della console. */
export function useConsoleLayout(): ConsoleLayout {
  return useSyncExternalStore(
    consoleLayout.subscribe,
    consoleLayout.getSnapshot,
    consoleLayout.getServerSnapshot
  );
}
