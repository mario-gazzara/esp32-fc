"use client";

import dynamic from "next/dynamic";
import { useState } from "react";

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
import { useStickAttitude } from "../hooks/use-stick-attitude";
import { formatSigned } from "../lib/format";
import { imuNotice, radioNotice } from "../lib/notices";
import { MAX_ANGLE_DEG } from "../lib/stick-attitude";
import { NoticeOverlay } from "./notice-overlay";

// three.js ha bisogno del browser (WebGL): niente prerender sul server.
const DroneScene = dynamic(() => import("./drone-scene"), {
  ssr: false,
  loading: () => <div className="bg-well size-full animate-pulse" />,
});

/** Chi muove il drone 3D: il sensore vero o gli stick della radio. */
type Source = "imu" | "sticks";

const SOURCES: { value: Source; label: string }[] = [
  { value: "imu", label: "IMU" },
  { value: "sticks", label: "Stick" },
];

type Props = { className?: string };

/** Il drone in 3D, orientato come quello vero, con gli angoli in gradi. */
export function AttitudePanel({ className }: Props) {
  const [source, setSource] = useState<Source>("imu");

  // Tutti e due ricevono sempre i dati: cambiando sorgente il drone è già
  // dove deve essere.
  const imuAttitude = useAttitude();
  const stickAttitude = useStickAttitude();
  const attitude = source === "imu" ? imuAttitude : stickAttitude;

  // Ridisegna gli angoli una volta per fotogramma: il valore lo legge
  // l'assetto, che riceve ogni pacchetto.
  const imu = useDrone((s) => s.imu);
  const rc = useDrone((s) => s.rc);
  const mode = useDrone((s) => s.link.mode);
  const streams = useDrone((s) => s.streams);

  const notice =
    source === "imu"
      ? imuNotice(mode, streams, imu !== null)
      : radioNotice(mode, streams, rc);
  const live = mode === "binary" && notice === null;
  const { roll, pitch, yaw } = attitude.euler;

  const chip = !live
    ? mode === "text"
      ? "Modalità testo"
      : "In attesa"
    : source === "imu"
      ? `IMU ${streams?.imu_hz ?? "?"} Hz`
      : `Radio ${streams?.rc_hz ?? "?"} Hz`;

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Assetto</PanelTitle>
        <Chip variant={live ? "data" : "warn"}>{chip}</Chip>
        <PanelSpacer />

        <div
          role="group"
          aria-label="Chi muove il drone"
          className="border-line-strong flex rounded-md border p-0.5"
        >
          {SOURCES.map(({ value, label }) => (
            <Button
              key={value}
              variant="ghost"
              size="sm"
              aria-pressed={source === value}
              className={cn(
                "h-[22px] rounded-[4px]",
                source === value && "bg-pill text-foreground"
              )}
              onClick={() => setSource(value)}
            >
              {label}
            </Button>
          ))}
        </div>

        <Button
          variant="warn"
          size="sm"
          disabled={!live}
          onClick={() => attitude.reset()}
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
          <DroneScene attitude={attitude} />
        </div>

        {live && (
          <div className="text-subtle pointer-events-none absolute top-3 left-3 flex gap-3.5 text-xs">
            <Legend className="border-amber">Muso</Legend>
            <Legend className="border-faint">Coda</Legend>
          </div>
        )}

        {live && source === "sticks" && (
          <p className="text-muted-foreground pointer-events-none absolute top-3 right-3 max-w-[220px] text-right text-[11px] leading-snug">
            Simulazione in modalità angle: gli stick inclinano il drone fino a{" "}
            {MAX_ANGLE_DEG}°, l&apos;imbardata lo fa girare.
          </p>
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
