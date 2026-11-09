"use client";

import { Panel, PanelHeader, PanelTitle } from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import type { Vector3 } from "@/lib/drone/events";

import { formatSigned } from "../lib/format";
import { imuNotice } from "../lib/notices";
import { CenteredBar } from "./centered-bar";
import { GyroChart } from "./gyro-chart";

const AXES = ["x", "y", "z"] as const;

/** Gli ultimi valori del sensore, come barre, e il giroscopio nel tempo. */
export function ImuPanel({ className }: { className?: string }) {
  const imu = useDrone((s) => s.imu);
  const mode = useDrone((s) => s.link.mode);
  const streams = useDrone((s) => s.streams);
  const live = mode === "binary" && !imuNotice(mode, streams, imu !== null);

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>IMU</PanelTitle>
      </PanelHeader>

      <div className="flex min-h-0 flex-1 flex-col gap-3 p-3">
        <div className="grid flex-none grid-cols-2 gap-5">
          <AxisBars
            title="Accelerometro"
            unit="g"
            vector={live ? (imu?.accel ?? null) : null}
            scale={2}
            digits={2}
          />
          <AxisBars
            title="Giroscopio"
            unit="°/s"
            vector={live ? (imu?.gyro ?? null) : null}
            scale={250}
            digits={1}
          />
        </div>

        <div className="flex min-h-0 flex-1 flex-col gap-1.5">
          <div className="text-muted-foreground flex items-center gap-3 text-[11px]">
            <span>Giroscopio, ultimi 5 s</span>
            <div className="flex-1" />
            <Swatch className="bg-data">X</Swatch>
            <Swatch className="bg-amber">Y</Swatch>
            <Swatch className="bg-foreground">Z</Swatch>
          </div>

          <div className="border-line bg-well relative min-h-10 flex-1 overflow-hidden rounded border">
            {live ? (
              <GyroChart />
            ) : (
              <div className="absolute inset-x-0 top-1/2 border-t border-dashed border-[#344154]" />
            )}
          </div>
        </div>
      </div>
    </Panel>
  );
}

type AxisBarsProps = {
  title: string;
  unit: string;
  vector: Vector3 | null;
  scale: number;
  digits: number;
};

function AxisBars({ title, unit, vector, scale, digits }: AxisBarsProps) {
  return (
    <div className="flex flex-col gap-[7px]">
      <span className="text-muted-foreground text-xs">
        {title} <span className="font-mono">{unit}</span>
      </span>

      {AXES.map((axis) => {
        const value = vector?.[axis] ?? null;

        return (
          <div
            key={axis}
            className="grid grid-cols-[12px_minmax(0,1fr)_46px] items-center gap-2"
          >
            <span className="text-muted-foreground font-mono text-[11px] uppercase">
              {axis}
            </span>
            <CenteredBar value={value} scale={scale} />
            <span className="text-right font-mono text-xs tabular-nums">
              {value === null ? "—" : formatSigned(value, digits)}
            </span>
          </div>
        );
      })}
    </div>
  );
}

function Swatch({
  className,
  children,
}: {
  className: string;
  children: React.ReactNode;
}) {
  return (
    <span className="flex items-center gap-1">
      <span className={`h-0.5 w-2.5 ${className}`} />
      {children}
    </span>
  );
}
