"use client";

import { useState } from "react";

import { Button } from "@/components/ui/button";
import { Panel, PanelHeader, PanelTitle } from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import { ApiError } from "@/lib/api/client";
import { droneStore } from "@/lib/drone/drone-store";
import type { Tuning } from "@/lib/drone/events";

import {
  AXES,
  AXIS_LABELS,
  type Axis,
  FIELDS,
  FIELD_MAX,
  type Field,
  RATE_MAX,
  type TuningDraft,
  draftOf,
  parseDraft,
  parseWhole,
  sameTuning,
} from "../lib/tuning";
import { tuningService } from "../services/tuning.service";
import { RatesChart } from "./rates-chart";

type SaveState =
  | { kind: "idle" }
  | { kind: "saving" }
  | { kind: "saved" }
  | { kind: "error"; message: string };

const FIELD_LABELS: Record<Field, string> = {
  p: "P",
  i: "I",
  d: "D",
  rate: "Max rate",
};

// Passo delle frecce: a ogni clic circa il 5-10% dei valori di partenza.
const FIELD_STEP: Record<Field, number> = {
  p: 0.1,
  i: 1,
  d: 0.001,
  rate: 10,
};

const describeTuning = (tuning: Tuning) =>
  AXES.map((axis) => {
    const { p, i, d, rate } = tuning[axis];
    return `${AXIS_LABELS[axis]} P${p} I${i} D${d} · ${rate} °/s`;
  }).join("\n");

/**
 * PID e max rate di ogni asse. Mostra i
 * valori del drone; quelli scritti qui restano una bozza finché non si preme
 * "Salva sul drone".
 */
export function TuningPanel({ className }: { className?: string }) {
  const tuning = useDrone((s) => s.tuning);
  const mode = useDrone((s) => s.link.mode);

  // null: nessuna modifica, si seguono i valori del drone.
  const [draft, setDraft] = useState<TuningDraft | null>(null);
  const [save, setSave] = useState<SaveState>({ kind: "idle" });

  const binary = mode === "binary";
  const shown = draft ?? draftOf(tuning);
  const parsed = parseDraft(shown);
  const changed =
    draft !== null &&
    (parsed === null || tuning === null || !sameTuning(parsed, tuning));

  const edit = (axis: Axis, field: Field, value: string) => {
    setDraft({ ...shown, [axis]: { ...shown[axis], [field]: value } });
    setSave({ kind: "idle" });
  };

  const submit = async () => {
    if (parsed === null) return;
    setSave({ kind: "saving" });

    try {
      // Non aspettiamo il prossimo messaggio del drone per mostrarla.
      droneStore.applyConfig({ tuning: await tuningService.set(parsed) });
      setDraft(null);
      setSave({ kind: "saved" });
    } catch (cause) {
      setSave({
        kind: "error",
        message: cause instanceof ApiError ? cause.message : String(cause),
      });
    }
  };

  // Il grafico segue i campi anche mentre li scrivi.
  const rates = {
    roll: parseWhole(shown.roll.rate, RATE_MAX),
    pitch: parseWhole(shown.pitch.rate, RATE_MAX),
    yaw: parseWhole(shown.yaw.rate, RATE_MAX),
  };

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Taratura</PanelTitle>
      </PanelHeader>

      <div className="flex min-h-0 flex-1 flex-col gap-4 overflow-y-auto p-4">
        <table className="w-full text-xs">
          <thead>
            <tr className="text-muted-foreground text-left">
              <th className="pb-2 font-normal">Asse</th>
              <th className="pb-2 font-normal">P</th>
              <th className="pb-2 font-normal">I</th>
              <th className="pb-2 font-normal">D</th>
              <th className="pb-2 font-normal">Max rate °/s</th>
            </tr>
          </thead>
          <tbody>
            {AXES.map((axis) => (
              <tr key={axis}>
                <th scope="row" className="py-1 pr-3 text-left font-medium">
                  {AXIS_LABELS[axis]}
                </th>
                {FIELDS.map((field) => (
                  <td key={field} className="py-1 pr-3 last:pr-0">
                    <NumberInput
                      label={`${FIELD_LABELS[field]} ${AXIS_LABELS[axis]}`}
                      max={FIELD_MAX[field]}
                      step={FIELD_STEP[field]}
                      decimal={field !== "rate"}
                      value={shown[axis][field]}
                      disabled={!binary}
                      onChange={(value) => edit(axis, field, value)}
                    />
                  </td>
                ))}
              </tr>
            ))}
          </tbody>
        </table>

        <div className="border-line bg-well flex flex-col gap-1 rounded-md border px-3 py-2 text-xs">
          <span className="text-muted-foreground">Sul drone adesso</span>
          <span className="font-mono whitespace-pre-wrap">
            {tuning === null ? "non ancora comunicato" : describeTuning(tuning)}
          </span>
          {draft !== null && parsed === null && (
            <span className="text-danger">
              Fuori scala: P 0-{FIELD_MAX.p}, I 0-{FIELD_MAX.i}, D 0-
              {FIELD_MAX.d}, rate 0-{RATE_MAX}.
            </span>
          )}
          {changed && parsed !== null && (
            <span className="text-warn whitespace-pre-wrap">
              Da salvare: {describeTuning(parsed)}
            </span>
          )}
        </div>

        <div className="flex flex-wrap items-center gap-2">
          <Button
            disabled={
              !binary || !changed || parsed === null || save.kind === "saving"
            }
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

        <section className="border-line flex flex-col gap-2 border-t pt-4">
          <h3 className="text-[13px] font-semibold">Anteprima rates</h3>
          <RatesChart rates={rates} />
        </section>
      </div>
    </Panel>
  );
}

type NumberInputProps = {
  label: string;
  max: number;
  step?: number;
  decimal?: boolean;
  value: string;
  disabled: boolean;
  onChange: (value: string) => void;
};

function NumberInput({
  label,
  max,
  step = 1,
  decimal = false,
  value,
  disabled,
  onChange,
}: NumberInputProps) {
  return (
    <input
      aria-label={label}
      type="number"
      inputMode={decimal ? "decimal" : "numeric"}
      min={0}
      max={max}
      step={step}
      placeholder="—"
      value={value}
      disabled={disabled}
      onChange={(event) => onChange(event.target.value)}
      className="border-line-strong bg-background text-foreground placeholder:text-muted-foreground h-[30px] w-full rounded-md border px-2.5 font-mono text-xs tabular-nums outline-none disabled:opacity-55"
    />
  );
}
