"use client";

import { useSyncExternalStore } from "react";

import {
  type DroneSnapshot,
  INITIAL_SNAPSHOT,
  droneStore,
} from "@/lib/drone/drone-store";

/**
 * Una parte dello stato del drone. Il componente si aggiorna al massimo una
 * volta per fotogramma. `select` deve restituire un campo dello snapshot, non
 * un oggetto nuovo: altrimenti React vedrebbe un cambiamento a ogni chiamata.
 */
export function useDrone<T>(select: (snapshot: DroneSnapshot) => T): T {
  return useSyncExternalStore(
    droneStore.subscribe,
    () => select(droneStore.getSnapshot()),
    () => select(INITIAL_SNAPSHOT)
  );
}
