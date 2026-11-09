"use client";

import dynamic from "next/dynamic";

import { Button } from "@/components/ui/button";
import { Chip } from "@/components/ui/chip";
import {
  Panel,
  PanelHeader,
  PanelSpacer,
  PanelTitle,
} from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import { cn } from "@/lib/utils";

import { useAttitude } from "../hooks/use-attitude";
import { formatSigned } from "../lib/format";
import { imuNotice } from "../lib/notices";
import { NoticeOverlay } from "./notice-overlay";

// three.js ha bisogno del browser (WebGL): niente prerender sul server.
const DroneScene = dynamic(() => import("./drone-scene"), {
  ssr: false,
  loading: () => <div className="bg-well size-full animate-pulse" />,
});

type Props = { className?: string };

/** Il drone in 3D, orientato come quello vero, con gli angoli in gradi. */
export function AttitudePanel({ className }: Props) {
  const filter = useAttitude();

  // Ridisegna gli angoli una volta per fotogramma: il valore lo legge il
  // filtro, che riceve ogni campione.
  const imu = useDrone((s) => s.imu);
  const mode = useDrone((s) => s.link.mode);
  const streams = useDrone((s) => s.streams);

  const notice = imuNotice(mode, streams, imu !== null);
  const live = mode === "binary" && notice === null;
  const { roll, pitch, yaw } = filter.euler;

  const chip = live
    ? `IMU ${streams?.imu_hz ?? "?"} Hz`
    : mode === "text"
      ? "Modalità testo"
      : "In attesa";

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Assetto</PanelTitle>
        <Chip variant={live ? "data" : "warn"}>{chip}</Chip>
        <PanelSpacer />
        <Button
          variant="warn"
          size="sm"
          disabled={!live}
          onClick={() => filter.reset()}
        >
          Azzera imbardata
        </Button>
      </PanelHeader>

      <div className="bg-well relative min-h-0 flex-1">
        {/* Senza dati il drone resta lì, spento: si capisce cosa ci sarà. */}
        <div
          className={cn(
            "absolute inset-0 transition-opacity",
            !live && "opacity-40"
          )}
        >
          <DroneScene filter={filter} />
        </div>

        {live && (
          <div className="text-subtle pointer-events-none absolute top-3 left-3 flex gap-3.5 text-xs">
            <Legend className="border-amber">Muso</Legend>
            <Legend className="border-faint">Coda</Legend>
          </div>
        )}

        {notice && mode !== "closed" && <NoticeOverlay notice={notice} />}
      </div>

      <dl className="border-line grid flex-none grid-cols-3 border-t">
        <Angle label="Rollio" value={live ? roll : null} />
        <Angle label="Beccheggio" value={live ? pitch : null} />
        <Angle label="Imbardata" value={live ? yaw : null} last />
      </dl>
    </Panel>
  );
}

function Legend({
  className,
  children,
}: {
  className: string;
  children: React.ReactNode;
}) {
  return (
    <span className="flex items-center gap-1.5">
      <span className={cn("size-2.5 rounded-full border-2", className)} />
      {children}
    </span>
  );
}

type AngleProps = { label: string; value: number | null; last?: boolean };

function Angle({ label, value, last = false }: AngleProps) {
  return (
    <div
      className={cn(
        "flex flex-col gap-0.5 px-4 py-2.5",
        !last && "border-line border-r"
      )}
    >
      <dt className="text-muted-foreground text-xs">{label}</dt>
      <dd className="font-mono text-[22px] font-medium tabular-nums">
        {value === null ? "—" : `${formatSigned(value, 1)}°`}
      </dd>
    </div>
  );
}
