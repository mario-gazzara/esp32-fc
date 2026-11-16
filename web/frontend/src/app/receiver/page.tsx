import type { Metadata } from "next";

import { Chip } from "@/components/ui/chip";
import { PageTitle } from "@/components/ui/panel";
import { ChannelMapPanel } from "@/features/channel-map/components/channel-map-panel";
import { ChannelOrderChips } from "@/features/channel-map/components/channel-order-chip";
import { LinkGate } from "@/features/connection/components/link-gate";
import { DeadbandPanel } from "@/features/deadband/components/deadband-panel";
import {
  ChannelsPanel,
  FramePanel,
  SticksPanel,
} from "@/features/telemetry/components/receiver-panels";

export const metadata: Metadata = {
  title: "Ricevente · AlphaFlight Configurator",
};

/** La radio vista dal drone: stick, frame, zona morta, mappa e i 16 canali. */
export default function ReceiverPage() {
  return (
    <>
      <div className="flex flex-none items-center gap-2.5">
        <PageTitle>Ricevente</PageTitle>
        <Chip>CRSF</Chip>
        <Chip>16 canali</Chip>
        <ChannelOrderChips />
      </div>

      <LinkGate>
        <div className="grid min-h-0 flex-1 grid-cols-[420px_minmax(0,1fr)] gap-4">
          <div className="flex min-h-0 flex-col gap-4 overflow-y-auto">
            <SticksPanel />
            <FramePanel />
            <DeadbandPanel className="flex-none" />
            <ChannelMapPanel className="flex-none" />
          </div>
          <ChannelsPanel />
        </div>
      </LinkGate>
    </>
  );
}
