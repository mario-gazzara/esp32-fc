import type { Metadata } from "next";

import { PageTitle } from "@/components/ui/panel";
import { AlignmentPanel } from "@/features/alignment/components/alignment-panel";
import { LinkGate } from "@/features/connection/components/link-gate";
import { GyroCalibrationPanel } from "@/features/telemetry/components/gyro-calibration-panel";
import { AttitudePanel } from "@/features/telemetry/components/attitude-panel";

export const metadata: Metadata = {
  title: "Assetto · AlphaFlight Configurator",
};

/** Il drone in grande, lo zero del gyro e come è montata l'IMU. */
export default function AttitudePage() {
  return (
    <>
      <PageTitle>Assetto</PageTitle>

      <LinkGate>
        <div className="grid min-h-0 flex-1 grid-cols-[minmax(0,1fr)_380px] gap-4">
          <AttitudePanel />
          <div className="flex min-h-0 flex-col gap-4">
            <GyroCalibrationPanel />
            <AlignmentPanel className="flex-1" />
          </div>
        </div>
      </LinkGate>
    </>
  );
}
