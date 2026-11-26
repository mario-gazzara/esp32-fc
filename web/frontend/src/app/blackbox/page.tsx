import type { Metadata } from "next";

import { PageTitle } from "@/components/ui/panel";
import { BlackboxPanel } from "@/features/blackbox/components/blackbox-panel";

export const metadata: Metadata = {
  title: "Blackbox · AlphaFlight Configurator",
};

/**
 * La registrazione in volo per il PID. Niente LinkGate: quella scaricata
 * resta nel backend anche a drone staccato.
 */
export default function BlackboxPage() {
  return (
    <>
      <PageTitle>Blackbox</PageTitle>
      <BlackboxPanel />
    </>
  );
}
