"use client";

import { useEffect, useRef, useState } from "react";

import { droneStore } from "@/lib/drone/drone-store";

import { SampleWindow } from "../lib/sample-window";

const WINDOW_US = 5_000_000;
// 1 kHz per 5 secondi, più un po' di margine.
const CAPACITY = 6000;
// La scala si allarga al valore più alto visto, a gradini tondi.
const SCALES = [50, 100, 250, 500, 1000, 2000];

/**
 * Il giroscopio degli ultimi 5 secondi, x azzurro, y ambra, z chiaro.
 * Disegnato su canvas e fuori da React: riceve ogni campione con onImu e
 * ridisegna al massimo una volta per fotogramma.
 */
export function GyroChart() {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const [scale, setScale] = useState(SCALES[0]);

  useEffect(() => {
    const canvas = canvasRef.current;
    const ctx = canvas?.getContext("2d");

    if (!canvas || !ctx) {
      return;
    }

    // I colori sono quelli del tema, letti da globals.css.
    const css = getComputedStyle(canvas);
    const color = (name: string) => css.getPropertyValue(name).trim();
    const axisColors = [
      color("--data"),
      color("--amber"),
      color("--foreground"),
    ];
    const zeroColor = color("--grip");

    const samples = new SampleWindow(WINDOW_US, CAPACITY);
    let dirty = true;

    const stopImu = droneStore.onImu((imu) => {
      samples.push(imu.time_us, imu.gyro);
      dirty = true;
    });

    const resize = () => {
      const { width, height } = canvas.getBoundingClientRect();
      const dpr = window.devicePixelRatio || 1;
      canvas.width = Math.max(1, Math.round(width * dpr));
      canvas.height = Math.max(1, Math.round(height * dpr));
      dirty = true;
    };
    const observer = new ResizeObserver(resize);
    observer.observe(canvas);
    resize();

    let frame = 0;
    const draw = () => {
      frame = requestAnimationFrame(draw);

      if (!dirty) return;
      dirty = false;

      const { width: w, height: h } = canvas;
      const dpr = window.devicePixelRatio || 1;
      const peak = samples.peak();
      const range = SCALES.find((s) => s >= peak) ?? SCALES[SCALES.length - 1];
      setScale(range);

      ctx.clearRect(0, 0, w, h);

      ctx.strokeStyle = zeroColor;
      ctx.lineWidth = dpr;
      ctx.setLineDash([4 * dpr, 4 * dpr]);
      ctx.beginPath();
      ctx.moveTo(0, h / 2);
      ctx.lineTo(w, h / 2);
      ctx.stroke();
      ctx.setLineDash([]);

      ctx.lineWidth = 1.5 * dpr;
      ctx.lineJoin = "round";
      // Un po' di margine sopra e sotto: il picco non tocca il bordo.
      const yScale = (h / 2) * 0.9;

      for (let axis = 0; axis < 3; axis++) {
        let first = true;
        ctx.beginPath();

        samples.forEach((age, x, y, z) => {
          const value = axis === 0 ? x : axis === 1 ? y : z;
          const px = w * (1 - age / WINDOW_US);
          const py = h / 2 - (value / range) * yScale;

          if (first) {
            ctx.moveTo(px, py);
            first = false;
          } else {
            ctx.lineTo(px, py);
          }
        });

        ctx.strokeStyle = axisColors[axis];
        ctx.stroke();
      }
    };

    frame = requestAnimationFrame(draw);

    return () => {
      stopImu();
      observer.disconnect();
      cancelAnimationFrame(frame);
    };
  }, []);

  return (
    <>
      <canvas
        ref={canvasRef}
        role="img"
        aria-label="Giroscopio sui tre assi negli ultimi 5 secondi"
        className="absolute inset-0 size-full"
      />
      <span className="text-dim pointer-events-none absolute top-1 left-1.5 font-mono text-[10px]">
        ±{scale} °/s
      </span>
    </>
  );
}
