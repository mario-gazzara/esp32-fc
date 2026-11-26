"use client";

import { useCallback, useMemo, useState } from "react";

import { Button } from "@/components/ui/button";
import { Chip } from "@/components/ui/chip";
import {
  Panel,
  PanelHeader,
  PanelSpacer,
  PanelTitle,
} from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import { channelMapOf } from "@/lib/drone/drone-store";
import { cn } from "@/lib/utils";

import { useRecording } from "../hooks/use-recording";
import {
  AXES,
  AXIS_LABELS,
  type Axis,
  axisCharts,
  downloadFraction,
  droneRecording,
  formatDuration,
  loopTiming,
} from "../lib/blackbox";
import { type TimeRange, TimelineChart } from "./timeline-chart";

const SYNC_KEY = "blackbox";

/**
 * La registrazione in volo: stato sul drone, scaricamento e i grafici di un
 * asse alla volta, tutti sullo stesso tratto di tempo.
 */
export function BlackboxPanel() {
  const { recording, error } = useRecording();
  const [axis, setAxis] = useState<Axis>("roll");
  const [zoom, setZoom] = useState<TimeRange | null>(null);

  const charts = useMemo(
    () => (recording === null ? [] : axisCharts(recording, axis)),
    [recording, axis]
  );
  const timing = useMemo(
    () => (recording === null ? null : loopTiming(recording)),
    [recording]
  );

  // Ogni grafico lo riporta anche quando non cambia: si aggiorna solo se cambia.
  const changeZoom = useCallback((range: TimeRange | null) => {
    setZoom((previous) => (sameRange(previous, range) ? previous : range));
  }, []);

  return (
    <div className="flex min-h-0 flex-1 flex-col gap-3">
      <RecordingStatus />

      <Panel className="flex-1">
        <PanelHeader>
          <PanelTitle>
            {recording === null
              ? "Registrazione"
              : `Registrazione #${recording.id}`}
          </PanelTitle>
          {recording !== null && (
            <span className="text-muted-foreground font-mono text-xs">
              {formatDuration(recording.time_s.length, recording.rate_hz)} ·{" "}
              {recording.rate_hz} Hz
            </span>
          )}
          {timing !== null && (
            <span className="font-mono text-xs tabular-nums">
              <span className="text-muted-foreground">Giro max </span>
              {timing.maxUs} µs
              <span className="text-muted-foreground"> · in ritardo </span>
              <span className={cn(timing.late > 0 && "text-warn")}>
                {timing.late}
              </span>
            </span>
          )}
          <PanelSpacer />
          <div role="group" aria-label="Asse" className="flex gap-1">
            {AXES.map((option) => (
              <Button
                key={option}
                size="sm"
                variant={option === axis ? "outline" : "ghost"}
                aria-pressed={option === axis}
                disabled={recording === null}
                onClick={() => setAxis(option)}
              >
                {AXIS_LABELS[option]}
              </Button>
            ))}
          </div>
          <Button
            size="sm"
            variant="quiet"
            disabled={zoom === null}
            onClick={() => setZoom(null)}
          >
            Tutto
          </Button>
        </PanelHeader>

        <div className="flex min-h-0 flex-1 flex-col gap-4 overflow-y-auto p-3">
          {error !== null && (
            <span role="alert" className="text-danger text-xs">
              {error}
            </span>
          )}
          {recording === null && error === null && (
            <span className="text-muted-foreground text-xs">
              Nessuna registrazione scaricata.
            </span>
          )}
          {recording !== null &&
            charts.map((spec, i) => (
              <TimelineChart
                key={spec.key}
                spec={spec}
                time={recording.time_s}
                syncKey={SYNC_KEY}
                zoom={zoom}
                onZoom={changeZoom}
                showTime={i === 0}
              />
            ))}
        </div>
      </Panel>
    </div>
  );
}

/** Una riga: cosa c'è sul drone, l'interruttore, lo scaricamento. */
function RecordingStatus() {
  const status = useDrone((s) => s.blackboxStatus);
  const download = useDrone((s) => s.blackboxDownload);
  const recordChannel = useDrone((s) => channelMapOf(s).record);

  const onDrone = droneRecording(status);
  const fraction = downloadFraction(download);
  const downloading = download !== null && download.received < download.total;

  return (
    <div className="flex flex-none flex-wrap items-center gap-2 text-xs">
      <span className="text-muted-foreground">Drone</span>
      {onDrone.kind === "unknown" && <Chip>—</Chip>}
      {onDrone.kind === "none" && <Chip>nessuna</Chip>}
      {onDrone.kind === "recording" && (
        <Chip variant="warn">REC #{onDrone.id}</Chip>
      )}
      {onDrone.kind === "stopped" && (
        <Chip variant="data">
          #{onDrone.id} · {onDrone.duration}
        </Chip>
      )}

      <span className="text-muted-foreground ml-3">Memoria</span>
      <Chip>
        {status === null
          ? "—"
          : formatDuration(status.capacity, status.rate_hz)}
      </Chip>

      <span className="text-muted-foreground ml-3">Interruttore</span>
      <Chip>CH{recordChannel + 1}</Chip>

      {downloading && fraction !== null && (
        <>
          <span className="text-muted-foreground ml-3">Download</span>
          <div
            role="progressbar"
            aria-label="Download della registrazione"
            aria-valuemin={0}
            aria-valuemax={download.total}
            aria-valuenow={download.received}
            className="bg-track h-1.5 w-32 overflow-hidden rounded-full"
          >
            <div
              className={cn("bg-data h-full rounded-full")}
              style={{ width: `${fraction * 100}%` }}
            />
          </div>
          <span className="font-mono tabular-nums">
            {download.received}/{download.total}
          </span>
        </>
      )}
    </div>
  );
}

function sameRange(a: TimeRange | null, b: TimeRange | null): boolean {
  return (
    a === b || (a !== null && b !== null && a[0] === b[0] && a[1] === b[1])
  );
}
