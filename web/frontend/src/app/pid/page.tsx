import type { Metadata } from "next";

import { Chip } from "@/components/ui/chip";
import { PageTitle } from "@/components/ui/panel";
import { LinkGate } from "@/features/connection/components/link-gate";
import { TuningPanel } from "@/features/tuning/components/tuning-panel";

export const metadata: Metadata = {
  title: "PID · AlphaFlight Configurator",
};

/** PID e max rate di ogni asse. */
export default function PidPage() {
  return (
    <>
      <div className="flex flex-none items-center gap-2.5">
        <PageTitle>PID</PageTitle>
        <Chip>Acro</Chip>
      </div>

      <LinkGate>
        <div className="grid min-h-0 flex-1 grid-cols-[minmax(0,560px)] gap-4">
          <TuningPanel />
        </div>
      </LinkGate>
    </>
  );
}
