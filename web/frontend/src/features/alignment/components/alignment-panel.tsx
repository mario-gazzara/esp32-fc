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
import { droneStore } from "@/lib/drone/drone-store";
import { cn } from "@/lib/utils";

import {
  ARROWS,
  ARROW_LABELS,
  type Alignment,
  decodeAlignment,
  describeAlignment,
  encodeAlignment,
} from "../lib/alignment";
import { alignmentService } from "../services/alignment.service";

const ARROW_OPTIONS = ARROWS.map((arrow) => ({
  value: arrow,
  label: ARROW_LABELS[arrow],
}));

const FLIP_OPTIONS = [
  { value: "up", label: "No, faccia in su" },
  { value: "down", label: "Sì, capovolto" },
] as const;

type SaveState =
  | { kind: "idle" }
  | { kind: "saving" }
  | { kind: "saved" }
  | { kind: "error"; message: string };

/**
 * Come è montato il chip dell'IMU. Mostra il valore del drone; quello scelto
 * qui resta una bozza finché non si preme "Salva sul drone".
 */
export function AlignmentPanel({ className }: { className?: string }) {
  const current = useDrone((s) => s.alignment);
  const mode = useDrone((s) => s.link.mode);

  // null: nessuna modifica, si segue il valore del drone.
  const [draft, setDraft] = useState<number | null>(null);
  const [save, setSave] = useState<SaveState>({ kind: "idle" });

  const binary = mode === "binary";
  const shown = draft ?? current;
  const value = shown === null ? null : decodeAlignment(shown);
  const changed = draft !== null && draft !== current;

  const edit = (changes: Partial<Alignment>) => {
    const base = decodeAlignment(shown ?? 0);
    setDraft(encodeAlignment({ ...base, ...changes }));
    setSave({ kind: "idle" });
  };

  const submit = async () => {
    if (draft === null) return;
    setSave({ kind: "saving" });

    try {
      const saved = await alignmentService.set(draft);

      // Non aspettiamo il prossimo messaggio del drone per mostrarlo.
      if (saved.alignment !== null) {
        droneStore.dispatch({ type: "config", alignment: saved.alignment });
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
        <PanelTitle>Allineamento IMU</PanelTitle>
        <PanelSpacer />
        {current !== null && <Chip>valore {current}</Chip>}
      </PanelHeader>

      <div className="flex min-h-0 flex-1 flex-col gap-4 overflow-y-auto p-4">
        <p className="text-subtle text-xs text-pretty">
          Come è montato il chip sul drone. Il firmware lo usa per girare gli
          assi del chip in quelli del drone: x avanti, y destra, z giù.
        </p>

        <Segmented
          name="arrow"
          legend="Freccia X del chip verso"
          options={ARROW_OPTIONS}
          value={value?.arrow ?? null}
          disabled={!binary}
          onChange={(arrow) => edit({ arrow })}
        />

        <Segmented
          name="flip"
          legend="Chip capovolto"
          options={FLIP_OPTIONS}
          value={value === null ? null : value.upsideDown ? "down" : "up"}
          disabled={!binary}
          onChange={(flip) => edit({ upsideDown: flip === "down" })}
        />

        <div className="border-line bg-well flex flex-col gap-1 rounded-md border px-3 py-2 text-xs">
          <span className="text-muted-foreground">Sul drone adesso</span>
          <span className="font-mono">
            {current === null
              ? "non ancora comunicato"
              : `${current} · ${describeAlignment(current)}`}
          </span>
          {changed && (
            <span className="text-warn">
              Da salvare: {draft} · {describeAlignment(draft)}
            </span>
          )}
        </div>

        <div className="flex flex-wrap items-center gap-2">
          <Button
            disabled={!binary || !changed || save.kind === "saving"}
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

        <p className="text-muted-foreground text-xs">
          Il drone lo tiene nella sua memoria: resta anche dopo un riavvio.
        </p>

        <HowToCheck />
      </div>
    </Panel>
  );
}

/** Le tre prove con il drone in mano, con l'accelerometro dal vivo. */
function HowToCheck() {
  const accel = useDrone((s) => s.imu?.accel ?? null);
  const format = (n: number | undefined) =>
    n === undefined ? "—" : (n < 0 ? "−" : "+") + Math.abs(n).toFixed(2);

  return (
    <section className="border-line flex flex-col gap-2 border-t pt-4">
      <h3 className="text-[13px] font-semibold">Come controllarlo</h3>

      <ol className="text-subtle flex list-decimal flex-col gap-1 pl-4 text-xs">
        <li>
          Drone fermo e in piano: Accel Z vicino a{" "}
          <span className="font-mono">−1 g</span>.
        </li>
        <li>
          Muso in giù: Accel X diventa{" "}
          <span className="text-foreground">negativo</span>.
        </li>
        <li>
          Lato destro in giù: Accel Y diventa{" "}
          <span className="text-foreground">negativo</span>.
        </li>
      </ol>

      <div className="border-line bg-well grid grid-cols-3 gap-2 rounded-md border px-3 py-2 font-mono text-xs tabular-nums">
        <span>X {format(accel?.x)}</span>
        <span>Y {format(accel?.y)}</span>
        <span>Z {format(accel?.z)}</span>
      </div>

      <p className="text-muted-foreground text-xs">
        Se una prova non torna, cambia la freccia o il capovolto, salva e
        riprova.
      </p>
    </section>
  );
}

type SegmentedProps<T extends string> = {
  name: string;
  legend: string;
  options: readonly { value: T; label: string }[];
  value: T | null;
  disabled: boolean;
  onChange: (value: T) => void;
};

/** Una scelta fra pochi valori, tutti in vista: radio vere, in fila. */
function Segmented<T extends string>({
  name,
  legend,
  options,
  value,
  disabled,
  onChange,
}: SegmentedProps<T>) {
  return (
    <fieldset disabled={disabled} className="flex flex-col gap-1.5">
      <legend className="text-muted-foreground mb-1.5 text-xs">{legend}</legend>
      <div
        className="border-line-strong bg-background grid gap-0.5 rounded-md border p-0.5"
        style={{
          gridTemplateColumns: `repeat(${options.length}, minmax(0, 1fr))`,
        }}
      >
        {options.map((option) => (
          <label
            key={option.value}
            className={cn(
              "text-subtle flex h-7 cursor-pointer items-center justify-center rounded-[5px] px-2 text-xs whitespace-nowrap transition-colors",
              "hover:bg-hover has-checked:bg-nav-active has-checked:text-foreground has-checked:font-medium",
              "has-focus-visible:outline-ring has-focus-visible:outline-2",
              disabled && "cursor-default opacity-55 hover:bg-transparent"
            )}
          >
            <input
              type="radio"
              name={name}
              value={option.value}
              checked={value === option.value}
              onChange={() => onChange(option.value)}
              className="sr-only"
            />
            {option.label}
          </label>
        ))}
      </div>
    </fieldset>
  );
}
