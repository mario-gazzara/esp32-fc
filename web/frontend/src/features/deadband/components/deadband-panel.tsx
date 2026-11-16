"use client";

import { useState } from "react";

import { Button } from "@/components/ui/button";
import { Panel, PanelHeader, PanelTitle } from "@/components/ui/panel";
import { useChannelMap } from "@/hooks/use-channel-map";
import { useDrone } from "@/hooks/use-drone";
import { ApiError } from "@/lib/api/client";
import { droneStore } from "@/lib/drone/drone-store";

import { DEADBAND_MAX, offsetFromCenter, parseDeadband } from "../lib/deadband";
import { deadbandService } from "../services/deadband.service";

type Draft = { deadband: string; yawDeadband: string };

type SaveState =
  | { kind: "idle" }
  | { kind: "saving" }
  | { kind: "saved" }
  | { kind: "error"; message: string };

const text = (value: number | null) => (value === null ? "" : String(value));

/**
 * La zona morta degli stick. Mostra il valore del drone; quello scritto qui
 * resta una bozza finché non si preme "Salva sul drone".
 */
export function DeadbandPanel({ className }: { className?: string }) {
  const deadband = useDrone((s) => s.deadband);
  const yawDeadband = useDrone((s) => s.yawDeadband);
  const mode = useDrone((s) => s.link.mode);

  // null: nessuna modifica, si segue il valore del drone.
  const [draft, setDraft] = useState<Draft | null>(null);
  const [save, setSave] = useState<SaveState>({ kind: "idle" });

  const binary = mode === "binary";
  const shown = draft ?? {
    deadband: text(deadband),
    yawDeadband: text(yawDeadband),
  };
  const parsed = {
    deadband: parseDeadband(shown.deadband),
    yawDeadband: parseDeadband(shown.yawDeadband),
  };
  const valid = parsed.deadband !== null && parsed.yawDeadband !== null;
  const changed =
    draft !== null &&
    (parsed.deadband !== deadband || parsed.yawDeadband !== yawDeadband);

  const edit = (changes: Partial<Draft>) => {
    setDraft({ ...shown, ...changes });
    setSave({ kind: "idle" });
  };

  const submit = async () => {
    if (parsed.deadband === null || parsed.yawDeadband === null) return;
    setSave({ kind: "saving" });

    try {
      const saved = await deadbandService.set(
        parsed.deadband,
        parsed.yawDeadband
      );

      // Non aspettiamo il prossimo messaggio del drone per mostrarlo.
      if (saved.deadband !== null && saved.yaw_deadband !== null) {
        droneStore.applyConfig({
          deadband: saved.deadband,
          yawDeadband: saved.yaw_deadband,
        });
      }
      setDraft(null);
      setSave({ kind: "saved" });
    } catch (cause) {
      setSave({
        kind: "error",
        message: cause instanceof ApiError ? cause.message : String(cause),
      });
    }
  };

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Zona morta stick</PanelTitle>
      </PanelHeader>

      <div className="flex flex-col gap-4 p-4">
        <p className="text-subtle text-xs text-pretty">
          Quanto puoi muovere lo stick attorno al centro prima che il drone se
          ne accorga, in unità CRSF. 0 è il valore di fabbrica: alzalo solo se
          lo stick lasciato andare non torna esattamente a 992.
        </p>

        <div className="grid grid-cols-2 gap-3">
          <NumberField
            id="deadband"
            label="Roll / Pitch"
            value={shown.deadband}
            disabled={!binary}
            onChange={(value) => edit({ deadband: value })}
          />
          <NumberField
            id="yaw-deadband"
            label="Yaw"
            value={shown.yawDeadband}
            disabled={!binary}
            onChange={(value) => edit({ yawDeadband: value })}
          />
        </div>

        <StickOffsets />

        <div className="border-line bg-well flex flex-col gap-1 rounded-md border px-3 py-2 text-xs">
          <span className="text-muted-foreground">Sul drone adesso</span>
          <span className="font-mono">
            {deadband === null || yawDeadband === null
              ? "non ancora comunicato"
              : `Roll/Pitch ${deadband} · Yaw ${yawDeadband}`}
          </span>
          {draft !== null && !valid && (
            <span className="text-danger">
              Scrivi un numero intero da 0 a {DEADBAND_MAX}.
            </span>
          )}
          {changed && valid && (
            <span className="text-warn">
              Da salvare: Roll/Pitch {parsed.deadband} · Yaw{" "}
              {parsed.yawDeadband}
            </span>
          )}
        </div>

        <div className="flex flex-wrap items-center gap-2">
          <Button
            disabled={!binary || !changed || !valid || save.kind === "saving"}
            onClick={() => void submit()}
          >
            {save.kind === "saving" ? "Salvataggio…" : "Salva sul drone"}
          </Button>
          {draft !== null && (
            <Button
              variant="ghost"
              size="sm"
              onClick={() => {
                setDraft(null);
                setSave({ kind: "idle" });
              }}
            >
              Annulla
            </Button>
          )}
          {save.kind === "saved" && (
            <span role="status" className="text-ok text-xs">
              Salvato sul drone.
            </span>
          )}
          {save.kind === "error" && (
            <span role="alert" className="text-danger text-xs">
              {save.message}
            </span>
          )}
        </div>
      </div>
    </Panel>
  );
}

type NumberFieldProps = {
  id: string;
  label: string;
  value: string;
  disabled: boolean;
  onChange: (value: string) => void;
};

function NumberField({
  id,
  label,
  value,
  disabled,
  onChange,
}: NumberFieldProps) {
  return (
    <div className="flex flex-col gap-1.5">
      <label htmlFor={id} className="text-muted-foreground text-xs">
        {label}
      </label>
      <input
        id={id}
        type="number"
        inputMode="numeric"
        min={0}
        max={DEADBAND_MAX}
        step={1}
        placeholder="—"
        value={value}
        disabled={disabled}
        onChange={(event) => onChange(event.target.value)}
        className="border-line-strong bg-background text-foreground placeholder:text-muted-foreground h-[30px] w-full rounded-md border px-2.5 font-mono text-xs tabular-nums outline-none disabled:opacity-55"
      />
    </div>
  );
}

/** Con gli stick lasciati andare: quanto sono lontani da 992, dal vivo. */
function StickOffsets() {
  const map = useChannelMap();
  const roll = useDrone((s) => offsetFromCenter(s.rc?.channels[map.roll]));
  const pitch = useDrone((s) => offsetFromCenter(s.rc?.channels[map.pitch]));
  const yaw = useDrone((s) => offsetFromCenter(s.rc?.channels[map.yaw]));
  const format = (n: number | null) =>
    n === null ? "—" : n === 0 ? "0" : (n < 0 ? "−" : "+") + Math.abs(n);

  return (
    <div className="flex flex-col gap-1.5">
      <span className="text-muted-foreground text-xs">
        Stick lasciati andare: scarto dal centro adesso
      </span>
      <div className="border-line bg-well grid grid-cols-3 gap-2 rounded-md border px-3 py-2 font-mono text-xs tabular-nums">
        <span>Roll {format(roll)}</span>
        <span>Pitch {format(pitch)}</span>
        <span>Yaw {format(yaw)}</span>
      </div>
    </div>
  );
}
