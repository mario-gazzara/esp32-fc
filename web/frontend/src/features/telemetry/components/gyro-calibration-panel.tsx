"use client";

import { useState } from "react";

import { Button } from "@/components/ui/button";
import { Panel, PanelHeader, PanelTitle } from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import { ApiError } from "@/lib/api/client";
import type { LogEntry } from "@/lib/drone/drone-store";

import { formatSigned } from "../lib/format";

import { useGyroAverage } from "../hooks/use-gyro-average";
import { isCalibrationLog } from "../lib/gyro-average";
import { gyroService } from "../services/gyro.service";

type SendState =
  { kind: "idle" } | { kind: "sending" } | { kind: "error"; message: string };

const lastCalibrationLog = (logs: readonly LogEntry[]) =>
  logs.findLast((entry) => isCalibrationLog(entry.text)) ?? null;

/** Lo zero del gyro: quanto segna da fermo e il tasto per rifarlo. */
export function GyroCalibrationPanel({ className }: { className?: string }) {
  const binary = useDrone((s) => s.link.mode) === "binary";
  const log = useDrone((s) => lastCalibrationLog(s.logs));
  // Ridisegna una volta per fotogramma: la media la tiene useGyroAverage.
  useDrone((s) => s.imu);
  const mean = useGyroAverage().mean();

  const [send, setSend] = useState<SendState>({ kind: "idle" });

  const calibrate = async () => {
    setSend({ kind: "sending" });
    try {
      await gyroService.calibrate();
      setSend({ kind: "idle" });
    } catch (cause) {
      setSend({
        kind: "error",
        message: cause instanceof ApiError ? cause.message : String(cause),
      });
    }
  };

  const axes = [
    ["Roll", mean?.x],
    ["Pitch", mean?.y],
    ["Yaw", mean?.z],
  ] as const;

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Gyro</PanelTitle>
      </PanelHeader>

      <div className="flex flex-col gap-3 p-4 text-xs">
        <dl className="grid grid-cols-3 gap-2">
          {axes.map(([label, value]) => (
            <div key={label} className="flex flex-col gap-0.5">
              <dt className="text-muted-foreground">{label} °/s · 1 s</dt>
              <dd className="font-mono tabular-nums">
                {value === undefined ? "—" : formatSigned(value, 2)}
              </dd>
            </div>
          ))}
        </dl>

        <div className="flex flex-wrap items-center gap-2">
          <Button
            disabled={!binary || send.kind === "sending"}
            onClick={() => void calibrate()}
          >
            Calibra gyro
          </Button>
          {send.kind === "error" && (
            <span role="alert" className="text-danger">
              {send.message}
            </span>
          )}
        </div>

        {log !== null && (
          <span
            role="status"
            className={
              log.level === "warning" ? "text-warn font-mono" : "font-mono"
            }
          >
            {log.text}
          </span>
        )}
      </div>
    </Panel>
  );
}
