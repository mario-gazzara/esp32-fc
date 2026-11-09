"use client";

import { LinkShortStatus } from "@/features/connection/components/link-pill";
import { useConsoleLayout } from "@/features/console/hooks/use-console-layout";
import { consoleLayout } from "@/features/console/lib/console-layout";
import { loopLevel } from "@/features/telemetry/lib/loop";
import { useDrone } from "@/hooks/use-drone";
import { APP_NAME, APP_VERSION } from "@/lib/app-info";
import { cn } from "@/lib/utils";

/** La riga in fondo: i numeri da tenere d'occhio, da qualsiasi pagina. */
export function StatusBar() {
  const status = useDrone((s) => s.status);
  const rc = useDrone((s) => s.rc);
  const { mode } = useConsoleLayout();
  const consoleShown = mode !== "closed";
  const loopWarn = status !== null && loopLevel(status.loop_max_us) !== "ok";

  return (
    <footer className="border-line bg-chrome text-subtle flex h-7 flex-none items-center gap-4 border-t px-3 text-xs whitespace-nowrap">
      <LinkShortStatus />
      <span className="font-mono tabular-nums">
        IMU {status ? `${status.imu_reads}/s` : "—"}
      </span>
      <span className={cn("font-mono tabular-nums", loopWarn && "text-warn")}>
        Loop {status ? `${status.loop_max_us} µs` : "—"}
      </span>
      <span className="font-mono tabular-nums">
        Radio {rc ? `${rc.frames_per_second} fr/s` : "—"}
      </span>

      <div className="flex-1" />

      <button
        type="button"
        aria-pressed={consoleShown}
        onClick={consoleLayout.toggle}
        className={cn(
          "text-foreground flex h-[22px] cursor-pointer items-center gap-1.5 rounded px-2 text-xs",
          consoleShown ? "bg-track" : "hover:bg-hover"
        )}
      >
        <svg
          viewBox="0 0 24 24"
          fill="none"
          stroke="currentColor"
          strokeWidth={2}
          strokeLinecap="round"
          strokeLinejoin="round"
          aria-hidden
          className="size-[13px]"
        >
          <path d="m5 8 4 4-4 4M12 16h7" />
        </svg>
        Console
      </button>
      <span className="text-muted-foreground">
        {APP_NAME} {APP_VERSION}
      </span>
    </footer>
  );
}
