"use client";

import { Panel, PanelHeader, PanelTitle } from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import { cn } from "@/lib/utils";

import { CELLS, batteryReading } from "../lib/battery";
import { formatUptime } from "../lib/format";
import { LOOP_LIMIT_US, type LoopLevel, loopLevel } from "../lib/loop";

const LOOP_TEXT: Record<LoopLevel, string> = {
  ok: "text-data",
  warn: "text-warn",
  danger: "text-danger",
};

const LOOP_BAR: Record<LoopLevel, string> = {
  ok: "bg-data",
  warn: "bg-warn",
  danger: "bg-danger",
};

// La batteria usa gli stessi tre livelli del loop, ma "ok" è verde: è il
// colore che ci si aspetta per una batteria carica.
const BATTERY_TEXT = {
  ok: "text-ok",
  warn: "text-warn",
  danger: "text-danger",
};
const BATTERY_BAR = { ok: "bg-ok", warn: "bg-warn", danger: "bg-danger" };

/** Le statistiche che il drone manda una volta al secondo. */
export function StatusPanel({ className }: { className?: string }) {
  const status = useDrone((s) => s.status);
  const level = status ? loopLevel(status.loop_max_us) : null;
  const loopFraction = status
    ? Math.min(status.loop_max_us / LOOP_LIMIT_US, 1)
    : 0;

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Stato</PanelTitle>
      </PanelHeader>

      <div className="flex min-h-0 flex-1 flex-col">
        <dl className="border-line grid flex-none grid-cols-2 border-b">
          <div className="border-line flex flex-col gap-0.5 border-r p-3">
            <dt className="text-muted-foreground text-xs">Letture IMU/s</dt>
            <dd className="font-mono text-[22px] font-medium tabular-nums">
              {status?.imu_reads ?? "—"}
            </dd>
          </div>
          <div className="flex flex-col gap-0.5 p-3">
            <dt className="text-muted-foreground text-xs">Errori IMU/s</dt>
            <dd
              className={cn(
                "font-mono text-[22px] font-medium tabular-nums",
                status && (status.imu_errors > 0 ? "text-danger" : "text-ok")
              )}
            >
              {status?.imu_errors ?? "—"}
            </dd>
          </div>
        </dl>

        <div className="border-line flex min-h-0 flex-1 flex-col justify-center gap-2 border-b p-3">
          <div className="flex items-baseline gap-1.5">
            <span className="text-muted-foreground text-xs">
              Loop più lungo
            </span>
            <div className="flex-1" />
            <span
              className={cn(
                "font-mono text-[22px] font-medium tabular-nums",
                level && LOOP_TEXT[level]
              )}
            >
              {status?.loop_max_us ?? "—"}
            </span>
            <span className="text-muted-foreground text-xs">µs</span>
          </div>

          <div
            role="meter"
            aria-label="Loop più lungo rispetto al limite"
            aria-valuemin={0}
            aria-valuemax={LOOP_LIMIT_US}
            aria-valuenow={status?.loop_max_us ?? 0}
            className="bg-track relative h-2 rounded"
          >
            {level && (
              <div
                className={cn(
                  "absolute inset-y-0 left-0 rounded",
                  LOOP_BAR[level]
                )}
                style={{ width: `${loopFraction * 100}%` }}
              />
            )}
            {/* Le soglie: da qui in poi diventa ambra, poi rosso. */}
            <span className="bg-tick absolute -top-0.5 left-[70%] h-3 w-px" />
            <span className="bg-tick absolute -top-0.5 left-[90%] h-3 w-px" />
          </div>

          <div className="text-muted-foreground flex justify-between font-mono text-[11px]">
            <span>0</span>
            <span>
              {status && status.loop_max_us < LOOP_LIMIT_US
                ? `margine ${LOOP_LIMIT_US - status.loop_max_us} µs`
                : ""}
            </span>
            <span>limite {LOOP_LIMIT_US}</span>
          </div>
        </div>

        <BatterySection />

        <div className="flex flex-none items-baseline justify-between p-3">
          <span className="text-muted-foreground text-xs">Acceso da</span>
          <span className="font-mono text-lg font-medium tabular-nums">
            {status ? formatUptime(status.uptime_ms) : "—"}
          </span>
        </div>
      </div>
    </Panel>
  );
}

/** Tensione della batteria, per cella, e i mV sul pin per calibrare. */
function BatterySection() {
  const battery = useDrone((s) => s.battery);
  const reading = battery ? batteryReading(battery.voltage_mv) : null;

  return (
    <div className="border-line flex flex-none flex-col gap-2 border-b p-3">
      <div className="flex items-baseline gap-1.5">
        <span className="text-muted-foreground text-xs">Batteria</span>
        <span className="text-muted-foreground font-mono text-[11px]">
          {CELLS}S
        </span>
        <div className="flex-1" />
        {reading ? (
          <>
            <span
              className={cn(
                "font-mono text-[22px] font-medium tabular-nums",
                BATTERY_TEXT[reading.level]
              )}
            >
              {reading.volts.toFixed(2)}
            </span>
            <span className="text-muted-foreground text-xs">V</span>
          </>
        ) : (
          <span className="text-muted-foreground text-xs">
            {battery ? "non collegata" : "—"}
          </span>
        )}
      </div>

      <div
        role="meter"
        aria-label="Carica della batteria, per cella"
        aria-valuemin={0}
        aria-valuemax={1}
        aria-valuenow={reading?.fraction ?? 0}
        className="bg-track relative h-2 rounded"
      >
        {reading && (
          <div
            className={cn(
              "absolute inset-y-0 left-0 rounded",
              BATTERY_BAR[reading.level]
            )}
            style={{ width: `${reading.fraction * 100}%` }}
          />
        )}
      </div>

      <div className="text-muted-foreground flex justify-between font-mono text-[11px] tabular-nums">
        <span>
          {reading ? `${reading.cellVolts.toFixed(2)} V/cella` : "V/cella —"}
        </span>
        {/* Per calibrare il partitore: V del tester / V sul pin. */}
        <span>pin {battery ? `${battery.pin_mv} mV` : "—"}</span>
      </div>
    </div>
  );
}
