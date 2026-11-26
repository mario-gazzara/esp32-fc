import type { ChannelMap } from "@/lib/drone/events";

/** Quella del drone appena flashato: AETR, armamento su CH5, registrazione su CH6. */
export const DEFAULT_CHANNEL_MAP: ChannelMap = {
  roll: 0,
  pitch: 1,
  throttle: 2,
  yaw: 3,
  arm: 4,
  record: 5,
};
