"use client";

import {
  Panel,
  PanelHeader,
  PanelSpacer,
  PanelTitle,
} from "@/components/ui/panel";
import { useChannelMap } from "@/hooks/use-channel-map";
import { useDrone } from "@/hooks/use-drone";
import { cn } from "@/lib/utils";

import { useNow } from "../hooks/use-now";
import { radioNotice } from "../lib/notices";
import {
  CHANNEL_COUNT,
  channelFunctions,
  crsfToUs,
  usPosition,
} from "../lib/rc";
import { NoticeOverlay } from "./notice-overlay";
import { StickBox } from "./stick-box";

/** I valori in µs dei canali, o null se non ci sono dati validi. */
function useChannelsUs(): (number | null)[] {
  const rc = useDrone((s) => s.rc);

  return Array.from({ length: CHANNEL_COUNT }, (_, i) =>
    rc ? crsfToUs(rc.channels[i] ?? 0) : null
  );
}

/** I due stick in grande, con i valori. */
export function SticksPanel() {
  const rc = useDrone((s) => s.rc);
  const mode = useDrone((s) => s.link.mode);
  const streams = useDrone((s) => s.streams);
  const notice = radioNotice(mode, streams, rc);
  const us = useChannelsUs();
  const map = useChannelMap();

  return (
    <Panel className="flex-none">
      <PanelHeader>
        <PanelTitle>Stick</PanelTitle>
        <span className="text-muted-foreground text-xs">Modo 2</span>
      </PanelHeader>

      <div className="relative grid grid-cols-2 gap-5 p-4">
        <Stick
          x={us[map.yaw]}
          y={us[map.throttle]}
          caption="Gas · Imbardata"
          values={[
            ["Gas", us[map.throttle]],
            ["Imbardata", us[map.yaw]],
          ]}
        />
        <Stick
          x={us[map.roll]}
          y={us[map.pitch]}
          caption="Beccheggio · Rollio"
          values={[
            ["Beccheggio", us[map.pitch]],
            ["Rollio", us[map.roll]],
          ]}
        />

        {notice && <NoticeOverlay notice={notice} cover />}
      </div>
    </Panel>
  );
}

type StickProps = {
  x: number | null;
  y: number | null;
  caption: string;
  values: [string, number | null][];
};

function Stick({ x, y, caption, values }: StickProps) {
  return (
    <figure className="flex flex-col items-center gap-2">
      <StickBox x={x} y={y} size="lg" />
      <figcaption className="text-muted-foreground text-xs">
        {caption}
      </figcaption>
      <div className="flex flex-col items-center font-mono text-xs tabular-nums">
        {values.map(([label, value]) => (
          <span key={label}>
            {label} {value ?? "—"}
          </span>
        ))}
      </div>
    </figure>
  );
}

/** Quanti frame arrivano e ogni quanto li giriamo al configurator. */
export function FramePanel() {
  const rc = useDrone((s) => s.rc);
  const receivedAt = useDrone((s) => s.rcReceivedAt);
  const streams = useDrone((s) => s.streams);
  const now = useNow(250);

  // Il drone manda i canali al ritmo scelto in Frequenze: questo è il tempo
  // dall'ultimo pacchetto arrivato qui, non dall'ultimo frame della ricevente.
  const age =
    now !== null && receivedAt !== null ? Math.max(0, now - receivedAt) : null;

  return (
    <Panel className="flex-none">
      <PanelHeader>
        <PanelTitle>Frame</PanelTitle>
      </PanelHeader>

      <dl className="flex flex-col px-4 pt-1 pb-2">
        <Row label="Frame CRSF/s" value={rc?.frames_per_second ?? 0} />
        <Row
          label="Ultimo pacchetto"
          value={age === null ? "—" : formatAge(age)}
        />
        <Row
          label="Invio al configurator"
          value={
            streams === null
              ? "—"
              : streams.rc_hz === 0
                ? "spento"
                : `${streams.rc_hz} Hz`
          }
          last
        />
      </dl>
    </Panel>
  );
}

function formatAge(ms: number): string {
  return ms < 10_000 ? `${ms} ms fa` : `${Math.round(ms / 1000)} s fa`;
}

type RowProps = { label: string; value: React.ReactNode; last?: boolean };

function Row({ label, value, last = false }: RowProps) {
  return (
    <div
      className={cn(
        "flex justify-between py-2",
        !last && "border-line-soft border-b"
      )}
    >
      <dt className="text-muted-foreground">{label}</dt>
      <dd className="font-mono tabular-nums">{value}</dd>
    </div>
  );
}

/** I 16 canali: funzione, posizione, valore e min/max dalla connessione. */
export function ChannelsPanel() {
  const us = useChannelsUs();
  const range = useDrone((s) => s.rcRange);
  const functions = channelFunctions(useChannelMap());

  return (
    <Panel>
      <PanelHeader>
        <PanelTitle>Canali</PanelTitle>
        <PanelSpacer />
        <span className="text-muted-foreground truncate text-xs">
          Valori in µs, da 988 a 2012. Min e max dall&apos;ultima connessione.
        </span>
      </PanelHeader>

      <div className="min-h-0 flex-1 overflow-y-auto px-4 pb-2">
        <table className="w-full table-fixed border-collapse">
          <colgroup>
            <col className="w-[64px]" />
            <col className="w-[120px]" />
            <col />
            <col className="w-[72px]" />
            <col className="w-[64px]" />
            <col className="w-[64px]" />
          </colgroup>
          <thead className="bg-panel text-muted-foreground sticky top-0 text-[11px]">
            <tr className="border-line h-8 border-b text-left">
              <th className="font-normal">Canale</th>
              <th className="font-normal">Funzione</th>
              <th className="font-normal">Posizione</th>
              <th className="text-right font-normal">Valore</th>
              <th className="text-right font-normal">Min</th>
              <th className="text-right font-normal">Max</th>
            </tr>
          </thead>
          <tbody>
            {us.map((value, i) => {
              const min = crsfToUs(range?.min[i] ?? 0);
              const max = crsfToUs(range?.max[i] ?? 0);
              // Mai mosso dalla connessione: probabilmente non è assegnato.
              const idle = min === max;

              return (
                <ChannelRow
                  key={i}
                  index={i}
                  name={functions[i].name}
                  mapped={functions[i].role !== null}
                  value={value}
                  min={min}
                  max={max}
                  idle={idle}
                />
              );
            })}
          </tbody>
        </table>
      </div>
    </Panel>
  );
}

type ChannelRowProps = {
  index: number;
  name: string;
  /** Uno dei comandi della mappa (stick o armamento): in grassetto. */
  mapped: boolean;
  value: number | null;
  min: number | null;
  max: number | null;
  idle: boolean;
};

function ChannelRow({
  index,
  name,
  mapped,
  value,
  min,
  max,
  idle,
}: ChannelRowProps) {
  const position = value === null ? null : usPosition(value);

  return (
    <tr className="border-line-faint hover:bg-pill h-7 border-b">
      <td className="text-muted-foreground font-mono text-xs">CH{index + 1}</td>
      <td
        className={cn(
          "text-[13px]",
          idle ? "text-muted-foreground" : "text-foreground",
          mapped && "font-medium"
        )}
      >
        {name}
      </td>
      <td className="pr-3">
        <div
          role="meter"
          aria-label={`CH${index + 1} ${name}`}
          aria-valuemin={988}
          aria-valuemax={2012}
          aria-valuenow={value ?? undefined}
          className="bg-track relative h-2 rounded"
        >
          {position !== null && (
            <div
              className={cn(
                "absolute inset-y-0 left-0 rounded",
                idle ? "bg-tick" : "bg-data"
              )}
              style={{ width: `${position * 100}%` }}
            />
          )}
          <span className="bg-tick absolute -top-0.5 left-1/2 h-3 w-px" />
          {position !== null && (
            <span
              className="bg-foreground absolute -top-0.5 h-3 w-0.5 rounded-[1px]"
              style={{ left: `calc(${position * 100}% - ${position * 2}px)` }}
            />
          )}
        </div>
      </td>
      <td className="text-right font-mono text-xs tabular-nums">
        {value ?? "—"}
      </td>
      <td className="text-muted-foreground text-right font-mono text-xs tabular-nums">
        {min ?? "—"}
      </td>
      <td className="text-muted-foreground text-right font-mono text-xs tabular-nums">
        {max ?? "—"}
      </td>
    </tr>
  );
}
