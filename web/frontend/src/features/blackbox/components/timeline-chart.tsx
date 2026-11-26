"use client";

import "uplot/dist/uPlot.min.css";

import { useEffect, useRef, useState } from "react";
import type uPlot from "uplot";

import { cn } from "@/lib/utils";

import type { ChartSpec, SeriesSlot } from "../lib/blackbox";

export type TimeRange = [number, number];

type TimelineChartProps = {
  spec: ChartSpec;
  time: number[];
  /** I grafici con la stessa chiave muovono il cursore insieme. */
  syncKey: string;
  /** null: tutta la registrazione. */
  zoom: TimeRange | null;
  onZoom: (range: TimeRange | null) => void;
  showTime?: boolean;
};

const SWATCH: Record<SeriesSlot, string> = {
  1: "bg-series-1",
  2: "bg-series-2",
  3: "bg-series-3",
  4: "bg-series-4",
};

/**
 * Una serie nel tempo, su canvas con uPlot. Trascinando si ingrandisce un
 * tratto, doppio clic torna a tutto; lo zoom lo tiene chi lo usa, così tutti
 * i grafici mostrano lo stesso tratto.
 */
export function TimelineChart({
  spec,
  time,
  syncKey,
  zoom,
  onZoom,
  showTime = false,
}: TimelineChartProps) {
  const hostRef = useRef<HTMLDivElement>(null);
  const plotRef = useRef<uPlot | null>(null);
  const onZoomRef = useRef(onZoom);
  const zoomRef = useRef(zoom);
  // Il campione sotto il cursore, anche se il cursore è su un altro grafico.
  const [index, setIndex] = useState<number | null>(null);

  useEffect(() => {
    onZoomRef.current = onZoom;
  }, [onZoom]);

  useEffect(() => {
    const host = hostRef.current;
    if (!host) return;

    let cancelled = false;
    let plot: uPlot | null = null;
    const observer = new ResizeObserver(() => {
      plot?.setSize({ width: host.clientWidth, height: host.clientHeight });
    });

    void import("uplot").then(({ default: UPlot }) => {
      if (cancelled) return;

      plot = new UPlot(
        chartOptions(host, spec, syncKey, setIndex, (range) =>
          onZoomRef.current(isWhole(range, time) ? null : range)
        ),
        [time, ...spec.series.map((series) => series.values)],
        host
      );
      plotRef.current = plot;
      applyZoom(plot, zoomRef.current, time);
      observer.observe(host);
    });

    return () => {
      cancelled = true;
      observer.disconnect();
      plot?.destroy();
      plotRef.current = null;
    };
  }, [spec, time, syncKey]);

  useEffect(() => {
    zoomRef.current = zoom;
    if (plotRef.current) applyZoom(plotRef.current, zoom, time);
  }, [zoom, time]);

  return (
    <div className="flex flex-col gap-1">
      <div className="flex min-h-5 flex-wrap items-center gap-x-4 gap-y-1 px-1 text-xs">
        <span className="font-semibold">{spec.title}</span>
        {spec.unit && <span className="text-dim">{spec.unit}</span>}
        {spec.series.map((series) => (
          <span key={series.label} className="flex items-center gap-1.5">
            <span
              aria-hidden
              className={cn("h-0.5 w-3 rounded-full", SWATCH[series.slot])}
            />
            <span className="text-foreground font-mono tabular-nums">
              {index === null
                ? "—"
                : formatValue(series.values[index], spec.decimals)}
            </span>
            <span className="text-muted-foreground">{series.label}</span>
          </span>
        ))}
        {spec.limit !== undefined && (
          <span className="flex items-center gap-1.5">
            <span
              aria-hidden
              className="border-tick w-3 border-t border-dashed"
            />
            <span className="text-muted-foreground">Limite ±{spec.limit}</span>
          </span>
        )}
        {showTime && (
          <span className="text-muted-foreground ml-auto font-mono tabular-nums">
            {index === null ? "t —" : `t ${time[index].toFixed(3)} s`}
          </span>
        )}
      </div>
      <div
        ref={hostRef}
        role="img"
        aria-label={`${spec.title}: ${spec.series.map((s) => s.label).join(", ")} nel tempo`}
        className="border-line bg-well h-[170px] overflow-hidden rounded-md border"
      />
    </div>
  );
}

function chartOptions(
  host: HTMLElement,
  spec: ChartSpec,
  syncKey: string,
  onCursor: (index: number | null) => void,
  onZoom: (range: TimeRange) => void
): uPlot.Options {
  // I colori e il font sono quelli del tema, letti da globals.css.
  const css = getComputedStyle(host);
  const token = (name: string) => css.getPropertyValue(name).trim();
  const text = token("--faint");
  const grid = token("--line");
  const surface = token("--well");
  const font = `10px ${token("--font-plex-mono") || "monospace"}`;
  const colors = spec.series.map((series) => token(`--series-${series.slot}`));
  const limit = spec.limit;

  const axis = {
    stroke: text,
    font,
    grid: { stroke: grid, width: 1 },
    ticks: { stroke: grid, width: 1, size: 4 },
  };

  return {
    width: host.clientWidth,
    height: host.clientHeight,
    legend: { show: false },
    padding: [8, 8, 0, 0],
    cursor: {
      y: false,
      sync: { key: syncKey },
      drag: { x: true, y: false, setScale: true },
      points: {
        size: 8,
        width: 2,
        fill: (_, i) => colors[i - 1],
        stroke: () => surface,
      },
    },
    scales: {
      x: { time: false },
      y: spec.range
        ? { range: spec.range }
        : limit === undefined
          ? {}
          : {
              // I limiti restano sempre in vista.
              range: (_, min, max) => [
                Math.min(min, -limit * 1.15),
                Math.max(max, limit * 1.15),
              ],
            },
    },
    axes: [
      { ...axis, values: (_, splits) => splits.map((s) => `${s} s`) },
      {
        ...axis,
        size: 52,
        values: (_, splits) =>
          splits.map((s) => formatValue(s, tickDecimals(splits))),
      },
    ],
    series: [
      {},
      ...spec.series.map((series, i) => ({
        label: series.label,
        stroke: colors[i],
        width: 1.5,
        points: { show: false },
      })),
    ],
    hooks: {
      setCursor: [(u) => onCursor(u.cursor.idx ?? null)],
      // Anche dopo il trascinamento e il doppio clic: uPlot cambia la scala.
      setScale: [
        (u, key) => {
          const { min, max } = u.scales.x;
          if (key === "x" && min !== undefined && max !== undefined) {
            onZoom([min, max]);
          }
        },
      ],
      draw: [
        (u) => {
          if (limit !== undefined) drawLimits(u, limit, token("--tick"));
        },
      ],
    },
  };
}

function applyZoom(plot: uPlot, zoom: TimeRange | null, time: number[]): void {
  if (time.length === 0) return;

  const [min, max] = zoom ?? [time[0], time[time.length - 1]];
  const current = plot.scales.x;
  if (current.min === min && current.max === max) return;

  plot.setScale("x", { min, max });
}

function isWhole([min, max]: TimeRange, time: number[]): boolean {
  return time.length === 0 || (min <= time[0] && max >= time[time.length - 1]);
}

function drawLimits(u: uPlot, limit: number, color: string): void {
  const ctx = u.ctx;
  const dpr = window.devicePixelRatio || 1;
  const { left, width } = u.bbox;

  ctx.save();
  ctx.strokeStyle = color;
  ctx.lineWidth = dpr;
  ctx.setLineDash([6 * dpr, 4 * dpr]);

  for (const value of [limit, -limit]) {
    const y = Math.round(u.valToPos(value, "y", true)) + 0.5;
    ctx.beginPath();
    ctx.moveTo(left, y);
    ctx.lineTo(left + width, y);
    ctx.stroke();
  }

  ctx.restore();
}

// Abbastanza decimali da distinguere due tacche vicine.
function tickDecimals(splits: number[]): number {
  if (splits.length < 2) return 0;
  const step = Math.abs(splits[1] - splits[0]);
  return step >= 1 ? 0 : Math.min(4, Math.ceil(-Math.log10(step)));
}

function formatValue(value: number | undefined, decimals: number): string {
  if (value === undefined || !Number.isFinite(value)) return "—";
  const text = Math.abs(value).toFixed(decimals);
  return value < 0 && Number(text) !== 0 ? `−${text}` : text;
}
