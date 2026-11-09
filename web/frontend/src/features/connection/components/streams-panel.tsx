"use client";

import { NativeSelect } from "@/components/ui/native-select";
import { Panel, PanelHeader, PanelTitle } from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import { droneStore } from "@/lib/drone/drone-store";
import type { Streams } from "@/lib/drone/streams";
import { cn } from "@/lib/utils";

import { linkService } from "../services/link.service";

const IMU_RATES = [0, 25, 50, 100, 200, 500, 1000];
const RC_RATES = [0, 10, 25, 50, 100];

/** Ogni quanto il drone manda IMU e canali al configurator. */
export function StreamsPanel({ className }: { className?: string }) {
  const streams = useDrone((s) => s.streams);

  const change = async (next: Streams) => {
    try {
      droneStore.setStreams(await linkService.setStreams(next));
    } catch {
      // Il backend ha rifiutato: resta il valore di prima, che è quello vero.
    }
  };

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Frequenze</PanelTitle>
      </PanelHeader>

      <div className="flex min-h-0 flex-1 flex-col justify-center gap-2.5 p-3">
        <RateField
          id="imu-rate"
          label="IMU"
          rates={IMU_RATES}
          value={streams?.imu_hz}
          onChange={(imu_hz) => streams && change({ ...streams, imu_hz })}
        />
        <RateField
          id="rc-rate"
          label="Canali radio"
          rates={RC_RATES}
          value={streams?.rc_hz}
          onChange={(rc_hz) => streams && change({ ...streams, rc_hz })}
        />
        <span className="text-muted-foreground text-[11px] leading-snug">
          Quanti dati al secondo il drone invia al configurator.
        </span>
      </div>
    </Panel>
  );
}

type RateFieldProps = {
  id: string;
  label: string;
  rates: number[];
  value: number | undefined;
  onChange: (hz: number) => void;
};

function RateField({ id, label, rates, value, onChange }: RateFieldProps) {
  // Un valore scelto altrove (backend, vecchia versione) resta selezionabile.
  const options =
    value === undefined || rates.includes(value)
      ? rates
      : [...rates, value].sort((a, b) => a - b);

  return (
    <div className="flex flex-col gap-1">
      <label htmlFor={id} className="text-muted-foreground text-xs">
        {label}
      </label>
      <NativeSelect
        id={id}
        value={value ?? ""}
        disabled={value === undefined}
        className={cn(value === undefined && "text-muted-foreground")}
        onChange={(event) => onChange(Number(event.target.value))}
      >
        {value === undefined && <option value="">—</option>}
        {options.map((hz) => (
          <option key={hz} value={hz}>
            {hz === 0 ? "spento" : `${hz} Hz`}
          </option>
        ))}
      </NativeSelect>
    </div>
  );
}
