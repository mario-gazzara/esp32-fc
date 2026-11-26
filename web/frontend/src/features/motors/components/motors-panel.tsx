"use client";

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
import { ApiError } from "@/lib/api/client";

import { MOTORS_FROM_ABOVE, type MotorInfo } from "../lib/motors";
import { motorsService } from "../services/motors.service";

type SendState =
  | { kind: "idle" }
  | { kind: "sending" }
  | { kind: "sent"; reversed: boolean }
  | { kind: "error"; message: string };

/**
 * Il verso di ogni motore, salvato nell'ESC con i comandi DShot. L'ESC non
 * dice qual è il verso attuale: si guarda il motore e si corregge.
 */
export function MotorsPanel({ className }: { className?: string }) {
  const binary = useDrone((s) => s.link.mode) === "binary";

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Verso dei motori</PanelTitle>
        <PanelSpacer />
        <Chip>vista dall&apos;alto · solo da disarmato</Chip>
      </PanelHeader>

      <div className="flex min-h-0 flex-1 flex-col gap-4 overflow-y-auto p-4">
        <div className="grid grid-cols-2 gap-3">
          {MOTORS_FROM_ABOVE.map((motor) => (
            <MotorCard key={motor.index} motor={motor} disabled={!binary} />
          ))}
        </div>
      </div>
    </Panel>
  );
}

function MotorCard({
  motor,
  disabled,
}: {
  motor: MotorInfo;
  disabled: boolean;
}) {
  const [send, setSend] = useState<SendState>({ kind: "idle" });

  const submit = async (reversed: boolean) => {
    setSend({ kind: "sending" });

    try {
      await motorsService.setDirection(motor.index, reversed);
      setSend({ kind: "sent", reversed });
    } catch (cause) {
      setSend({
        kind: "error",
        message: cause instanceof ApiError ? cause.message : String(cause),
      });
    }
  };

  const busy = disabled || send.kind === "sending";

  return (
    <div
      role="group"
      aria-label={motor.label}
      className="border-line bg-well flex flex-col gap-2 rounded-md border p-3"
    >
      <div className="flex items-center gap-2">
        <span className="font-mono text-[13px] font-semibold">
          {motor.label}
        </span>
        <span className="text-subtle text-xs">{motor.position}</span>
      </div>

      <Chip className="self-start">deve girare {motor.spin}</Chip>

      <div className="flex gap-2">
        <Button
          variant="quiet"
          size="sm"
          disabled={busy}
          onClick={() => void submit(false)}
        >
          Normale
        </Button>
        <Button
          variant="quiet"
          size="sm"
          disabled={busy}
          onClick={() => void submit(true)}
        >
          Invertito
        </Button>
      </div>

      {send.kind === "sent" && (
        <span role="status" className="text-ok text-xs">
          Inviato: {send.reversed ? "invertito" : "normale"}.
        </span>
      )}
      {send.kind === "error" && (
        <span role="alert" className="text-danger text-xs">
          {send.message}
        </span>
      )}
    </div>
  );
}
