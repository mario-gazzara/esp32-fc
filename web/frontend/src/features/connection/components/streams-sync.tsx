"use client";

import { useEffect } from "react";

import { useDrone } from "@/hooks/use-drone";
import { droneStore } from "@/lib/drone/drone-store";
import type { Streams } from "@/lib/drone/streams";

import { linkService } from "../services/link.service";

// Se nessuno ha ancora scelto, quanto basta perché il drone 3D si muova fluido.
const DEFAULT_STREAMS: Streams = { imu_hz: 100, rc_hz: 25 };

/**
 * Legge le frequenze dal backend appena risponde e le mette nello store, così
 * le vedono tutte le pagine. Il backend le ricorda e le rimanda al drone a
 * ogni riconnessione.
 */
export function StreamsSync() {
  const socket = useDrone((s) => s.socket);

  useEffect(() => {
    if (socket !== "open") {
      return;
    }

    const load = async () => {
      const current = await linkService.getStreams();
      const untouched = current.imu_hz === 0 && current.rc_hz === 0;
      droneStore.setStreams(
        untouched ? await linkService.setStreams(DEFAULT_STREAMS) : current
      );
    };

    load().catch(() => droneStore.setStreams(null));
  }, [socket]);

  return null;
}
