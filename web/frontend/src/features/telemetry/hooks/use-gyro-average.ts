"use client";

import { useEffect, useState } from "react";

import { droneStore } from "@/lib/drone/drone-store";

import { GyroAverage } from "../lib/gyro-average";

/** Riceve ogni campione IMU, non solo uno per fotogramma. */
export function useGyroAverage(): GyroAverage {
  const [average] = useState(() => new GyroAverage());

  useEffect(
    () => droneStore.onImu((imu) => average.push(imu.time_us, imu.gyro)),
    [average]
  );

  return average;
}
