"use client";

import { useEffect, useState } from "react";

import { droneStore } from "@/lib/drone/drone-store";

import { AttitudeFilter } from "../lib/attitude";

/**
 * Un filtro dell'assetto che riceve ogni campione IMU, non solo uno per
 * fotogramma: saltarne qualcuno vorrebbe dire perdere pezzi di rotazione.
 */
export function useAttitude(): AttitudeFilter {
  const [filter] = useState(() => new AttitudeFilter());

  useEffect(
    () =>
      droneStore.onImu((imu) =>
        filter.update({ timeUs: imu.time_us, accel: imu.accel, gyro: imu.gyro })
      ),
    [filter]
  );

  return filter;
}
