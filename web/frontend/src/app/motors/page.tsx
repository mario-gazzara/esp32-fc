import type { Metadata } from "next";

import { PageTitle } from "@/components/ui/panel";
import { LinkGate } from "@/features/connection/components/link-gate";
import { MotorsPanel } from "@/features/motors/components/motors-panel";

export const metadata: Metadata = {
  title: "Motori · AlphaFlight Configurator",
};

/** Il verso di rotazione dei quattro motori. */
export default function MotorsPage() {
  return (
    <>
      <PageTitle>Motori</PageTitle>

      <LinkGate>
        <div className="grid min-h-0 flex-1 grid-cols-[minmax(0,560px)] gap-4">
          <MotorsPanel />
        </div>
      </LinkGate>
    </>
  );
}
