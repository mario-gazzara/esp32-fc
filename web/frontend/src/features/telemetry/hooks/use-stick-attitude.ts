"use client";

import { useEffect, useState } from "react";

import { channelMapOf, droneStore } from "@/lib/drone/drone-store";

import { StickAttitude } from "../lib/stick-attitude";

/**
 * L'assetto comandato dagli stick. Come per l'IMU riceve ogni pacchetto dei
 * canali, non uno per fotogramma: l'imbardata si integra nel tempo.
 */
export function useStickAttitude(): StickAttitude {
  const [attitude] = useState(() => new StickAttitude());

  useEffect(
    () =>
      droneStore.onRc((rc) =>
        attitude.update({
          timeUs: rc.time_us,
          channels: rc.channels,
          map: channelMapOf(droneStore.getSnapshot()),
        })
      ),
    [attitude]
  );

  return attitude;
}
