import { cn } from "@/lib/utils";

import { AXES, AXIS_LABELS, type Axis, chartTop } from "../lib/tuning";

// Stessi colori del grafico del giroscopio: x blu, y ambra, z chiaro.
const AXIS_COLORS: Record<Axis, { line: string; swatch: string }> = {
  roll: { line: "stroke-data", swatch: "bg-data" },
  pitch: { line: "stroke-amber", swatch: "bg-amber" },
  yaw: { line: "stroke-foreground", swatch: "bg-foreground" },
};

const WIDTH = 300;
const HEIGHT = 150;
const PAD = 10;

/**
 * Da posizione dello stick (orizzontale, -100%..100%) a velocità chiesta
 * (verticale), come l'anteprima dei rates di Betaflight. Per ora è una
 * retta: lo stick a metà chiede metà del max rate.
 */
export function RatesChart({ rates }: { rates: Record<Axis, number | null> }) {
  const top = chartTop(AXES.map((axis) => rates[axis]));
  const y = (dps: number) => HEIGHT / 2 - (dps / top) * (HEIGHT / 2 - PAD);

  return (
    <div className="flex flex-col gap-2">
      <div className="border-line bg-well relative rounded-md border">
        <svg
          viewBox={`0 0 ${WIDTH} ${HEIGHT}`}
          role="img"
          aria-label="Velocità chiesta in funzione della posizione dello stick"
          className="block h-auto w-full"
        >
          <line
            x1={WIDTH / 2}
            x2={WIDTH / 2}
            y1={0}
            y2={HEIGHT}
            className="stroke-grip"
          />
          <line
            x1={0}
            x2={WIDTH}
            y1={HEIGHT / 2}
            y2={HEIGHT / 2}
            className="stroke-grip"
          />
          {AXES.map((axis) => {
            const rate = rates[axis];
            if (rate === null) return null;

            return (
              <line
                key={axis}
                x1={0}
                x2={WIDTH}
                y1={y(-rate)}
                y2={y(rate)}
                strokeWidth={2}
                strokeLinecap="round"
                className={AXIS_COLORS[axis].line}
              />
            );
          })}
        </svg>
        <span className="text-dim absolute top-1.5 left-2 font-mono text-[10px]">
          +{top} °/s
        </span>
        <span className="text-dim absolute bottom-1.5 left-2 font-mono text-[10px]">
          −{top} °/s
        </span>
        <span className="text-dim absolute right-2 bottom-1.5 text-[10px]">
          stick →
        </span>
      </div>

      <div className="flex flex-wrap gap-x-4 gap-y-1 text-xs">
        {AXES.map((axis) => (
          <span key={axis} className="flex items-center gap-1.5">
            <span
              aria-hidden
              className={cn("size-2 rounded-full", AXIS_COLORS[axis].swatch)}
            />
            {AXIS_LABELS[axis]}
            <span className="text-subtle font-mono tabular-nums">
              {rates[axis] === null ? "—" : `${rates[axis]} °/s`}
            </span>
          </span>
        ))}
      </div>
    </div>
  );
}
