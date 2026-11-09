"use client";

import { useEffect } from "react";

import { StreamsSync } from "@/features/connection/components/streams-sync";
import { connectDroneSocket } from "@/lib/drone/drone-socket";
import { droneStore } from "@/lib/drone/drone-store";

/**
 * Tiene aperto il WebSocket verso il backend finché la pagina è aperta, e
 * legge le frequenze appena il backend risponde.
 */
export function DroneSocket() {
  useEffect(() => connectDroneSocket(droneStore), []);

  return <StreamsSync />;
}
