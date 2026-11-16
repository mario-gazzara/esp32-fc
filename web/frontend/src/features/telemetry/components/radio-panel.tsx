"use client";

import {
  Panel,
  PanelHeader,
  PanelSpacer,
  PanelTitle,
} from "@/components/ui/panel";
import { useChannelMap } from "@/hooks/use-channel-map";
import { useDrone } from "@/hooks/use-drone";

import { radioNotice } from "../lib/notices";
import { channelFunctions, crsfToUs, usPosition } from "../lib/rc";
import { NoticeOverlay } from "./notice-overlay";
import { StickBox } from "./stick-box";

/** Gli stick e i primi interruttori della radio, in piccolo. */
export function RadioPanel({ className }: { className?: string }) {
  const rc = useDrone((s) => s.rc);
  const mode = useDrone((s) => s.link.mode);
  const streams = useDrone((s) => s.streams);
  const notice = radioNotice(mode, streams, rc);
  const map = useChannelMap();

  // Gli interruttori: l'armamento e i primi tre AUX senza un comando.
  const free = channelFunctions(map)
    .map((f, channel) => ({ ...f, channel }))
    .filter((f) => f.role === null && f.channel >= 4);
  const switches = [
    { channel: map.arm, label: "ARM" },
    ...free.slice(0, 3).map((f) => ({ channel: f.channel, label: f.name })),
  ];

  const us = (channel: number) =>
    rc && !notice ? crsfToUs(rc.channels[channel] ?? 0) : null;

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Radio</PanelTitle>
        <PanelSpacer />
        <span className="text-muted-foreground text-xs">
          <span className="text-foreground font-mono tabular-nums">
            {rc?.frames_per_second ?? 0}
          </span>{" "}
          frame CRSF/s
        </span>
      </PanelHeader>

      <div className="relative flex min-h-0 flex-1 items-center gap-5 px-4">
        {/* Modo 2: gas e imbardata a sinistra, beccheggio e rollio a destra. */}
        <figure className="flex flex-col items-center gap-1.5">
          <StickBox x={us(map.yaw)} y={us(map.throttle)} />
          <figcaption className="text-muted-foreground text-[11px]">
            Gas · Imbardata
          </figcaption>
        </figure>
        <figure className="flex flex-col items-center gap-1.5">
          <StickBox x={us(map.roll)} y={us(map.pitch)} />
          <figcaption className="text-muted-foreground text-[11px]">
            Beccheggio · Rollio
          </figcaption>
        </figure>

        <div className="flex min-w-0 flex-1 flex-col gap-[9px]">
          {switches.map(({ channel, label }) => {
            const value = us(channel);

            return (
              <div
                key={channel}
                className="grid grid-cols-[38px_minmax(0,1fr)_36px] items-center gap-2"
              >
                <span className="text-muted-foreground text-[11px]">
                  {label}
                </span>
                <div className="bg-track relative h-1.5 rounded-[3px]">
                  {value !== null && (
                    <div
                      className="bg-data absolute inset-y-0 left-0 rounded-[3px]"
                      style={{ width: `${usPosition(value) * 100}%` }}
                    />
                  )}
                </div>
                <span className="text-right font-mono text-[11px] tabular-nums">
                  {value ?? "—"}
                </span>
              </div>
            );
          })}
        </div>

        {notice && <NoticeOverlay notice={notice} cover />}
      </div>
    </Panel>
  );
}
