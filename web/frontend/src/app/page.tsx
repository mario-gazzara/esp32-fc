import { PageTitle } from "@/components/ui/panel";
import { LinkGate } from "@/features/connection/components/link-gate";
import { StreamsPanel } from "@/features/connection/components/streams-panel";
import { AttitudePanel } from "@/features/telemetry/components/attitude-panel";
import { ImuPanel } from "@/features/telemetry/components/imu-panel";
import { RadioPanel } from "@/features/telemetry/components/radio-panel";
import { StatusPanel } from "@/features/telemetry/components/status-panel";

/** Tutto in una schermata: assetto, sensore, stato, radio e frequenze. */
export default function DashboardPage() {
  return (
    <>
      <PageTitle>Dashboard</PageTitle>

      <LinkGate>
        <div className="grid min-h-0 flex-1 grid-cols-12 grid-rows-[minmax(0,1fr)_220px] gap-4">
          <AttitudePanel className="col-span-5 row-span-2" />
          <ImuPanel className="col-start-6 col-end-10 row-start-1" />
          <StatusPanel className="col-start-10 col-end-13 row-start-1" />
          <RadioPanel className="col-start-6 col-end-11 row-start-2" />
          <StreamsPanel className="col-start-11 col-end-13 row-start-2" />
        </div>
      </LinkGate>
    </>
  );
}
