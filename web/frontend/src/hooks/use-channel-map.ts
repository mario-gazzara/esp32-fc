"use client";

import { useDrone } from "@/hooks/use-drone";
import { channelMapOf } from "@/lib/drone/drone-store";
import type { ChannelMap } from "@/lib/drone/events";

/** Su quale canale arriva ogni comando (AETR finché il drone non lo dice). */
export function useChannelMap(): ChannelMap {
  return useDrone(channelMapOf);
}
