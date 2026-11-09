import { cn } from "@/lib/utils";

import { usPosition } from "../lib/rc";

type Props = {
  /** Orizzontale e verticale, in µs; null = canale mai ricevuto. */
  x: number | null;
  y: number | null;
  size?: "sm" | "lg";
};

/** Il quadrato di uno stick con il pallino dove sta adesso. */
export function StickBox({ x, y, size = "sm" }: Props) {
  return (
    <div
      className={cn(
        "border-line-strong bg-well relative flex-none border",
        size === "sm" ? "size-24 rounded-md" : "size-42 rounded-lg"
      )}
    >
      <span className="bg-line absolute inset-y-0 left-1/2 w-px" />
      <span className="bg-line absolute inset-x-0 top-1/2 h-px" />

      {x !== null && y !== null && (
        <span
          className={cn(
            "bg-amber absolute -translate-x-1/2 translate-y-1/2 rounded-full",
            size === "sm" ? "size-3" : "size-4"
          )}
          style={{
            left: `${usPosition(x) * 100}%`,
            bottom: `${usPosition(y) * 100}%`,
          }}
        />
      )}
    </div>
  );
}
