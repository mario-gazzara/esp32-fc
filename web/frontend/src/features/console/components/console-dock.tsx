"use client";

import { ArrowDown, ChevronUp, Minus, Search, X } from "lucide-react";
import { useLayoutEffect, useMemo, useRef, useState } from "react";

import { Button } from "@/components/ui/button";
import { useDrone } from "@/hooks/use-drone";
import { type LogEntry, droneStore } from "@/lib/drone/drone-store";
import { cn } from "@/lib/utils";

import { useConsoleLayout } from "../hooks/use-console-layout";
import { clampHeight, consoleLayout } from "../lib/console-layout";

// Entro questa distanza dal fondo si considera "in fondo": segue i nuovi.
const BOTTOM_SLACK_PX = 24;
const KEYBOARD_STEP_PX = 16;
const BAR_HEIGHT_PX = 36;

type Level = LogEntry["level"] | "testo";

const LEVEL_COLOR: Record<Level, string> = {
  debug: "text-log-debug",
  info: "text-log-info",
  warning: "text-log-warning",
  error: "text-log-error",
  testo: "text-log-plain",
};

// Le righe stampate in modalità testo non hanno un livello vero.
const levelOf = (entry: LogEntry): Level =>
  entry.source === "text" ? "testo" : entry.level;

const timeOf = (entry: LogEntry) =>
  new Date(entry.receivedAt).toLocaleTimeString("it-IT");

/**
 * I messaggi del drone (frame LOG in binario, righe stampate in modalità
 * testo), agganciati in fondo alla colonna dei contenuti.
 */
export function ConsoleDock() {
  const { mode, height } = useConsoleLayout();
  const logs = useDrone((s) => s.logs);

  if (mode === "closed") {
    return null;
  }

  const open = mode === "open";
  const last = logs.at(-1);

  return (
    <section
      aria-label="Console"
      className="border-line-strong bg-chrome flex max-h-[60vh] flex-none flex-col border-t"
      style={{ height: open ? height : BAR_HEIGHT_PX }}
    >
      {open && <ResizeGrip height={height} />}

      {open ? (
        <OpenConsole logs={logs} />
      ) : (
        <Header>
          <span className="text-muted-foreground flex min-w-0 flex-1 gap-3 font-mono text-xs">
            {last ? (
              <>
                <span className="flex-none tabular-nums">{timeOf(last)}</span>
                <span title={last.text} className="truncate">
                  {last.text}
                </span>
              </>
            ) : (
              "Nessun messaggio"
            )}
          </span>
          <WindowButtons open={false} />
        </Header>
      )}
    </section>
  );
}

function OpenConsole({ logs }: { logs: readonly LogEntry[] }) {
  const [filter, setFilter] = useState("");
  const list = useRef<HTMLOListElement>(null);

  // Segue gli ultimi messaggi finché chi legge non scorre in su; da lì in poi
  // conta quelli arrivati dopo (pausedAt = l'ultimo id visto).
  const [pausedAt, setPausedAt] = useState<number | null>(null);
  const following = pausedAt === null;

  const visible = useMemo(() => {
    const needle = filter.trim().toLowerCase();

    return needle === ""
      ? logs
      : logs.filter(
          (entry) =>
            entry.text.toLowerCase().includes(needle) ||
            levelOf(entry).includes(needle)
        );
  }, [logs, filter]);

  const newCount =
    pausedAt === null ? 0 : visible.filter((e) => e.id > pausedAt).length;

  useLayoutEffect(() => {
    if (following && list.current) {
      list.current.scrollTop = list.current.scrollHeight;
    }
  }, [visible, following]);

  const onScroll = () => {
    const el = list.current;
    if (!el) return;

    const atBottom =
      el.scrollHeight - el.scrollTop - el.clientHeight < BOTTOM_SLACK_PX;

    if (atBottom && !following) {
      setPausedAt(null);
    } else if (!atBottom && following) {
      setPausedAt(logs.at(-1)?.id ?? 0);
    }
  };

  const jumpToBottom = () => {
    setPausedAt(null);
    if (list.current) {
      list.current.scrollTop = list.current.scrollHeight;
    }
  };

  return (
    <>
      <Header>
        <span className="text-muted-foreground flex items-center gap-1.5 text-xs">
          <span
            className={cn(
              "size-1.5 rounded-full",
              following ? "bg-ok" : "bg-muted-foreground"
            )}
          />
          {following ? "Segue i nuovi messaggi" : "In pausa"}
        </span>

        <div className="flex-1" />

        <span className="relative flex items-center">
          <label htmlFor="console-filter" className="sr-only">
            Filtra i messaggi
          </label>
          <Search
            aria-hidden
            className="text-muted-foreground pointer-events-none absolute left-2.5 size-3.5"
          />
          <input
            id="console-filter"
            type="search"
            placeholder="Filtra i messaggi"
            value={filter}
            onChange={(event) => setFilter(event.target.value)}
            className="border-line-strong bg-background text-foreground placeholder:text-muted-foreground h-[26px] w-60 rounded-md border pr-2.5 pl-7 text-xs outline-none"
          />
        </span>

        <Button
          variant="quiet"
          size="sm"
          onClick={() => droneStore.clearLogs()}
        >
          Pulisci
        </Button>

        <WindowButtons open />
      </Header>

      <div className="border-line-faint relative flex min-h-0 flex-1 border-t">
        <ol
          ref={list}
          onScroll={onScroll}
          aria-live="off"
          className="min-w-0 flex-1 overflow-y-auto py-1.5 font-mono text-xs"
        >
          {visible.length === 0 && (
            <li className="text-muted-foreground flex h-5 items-center px-4">
              {logs.length === 0
                ? "Nessun messaggio"
                : "Nessun messaggio corrisponde al filtro"}
            </li>
          )}
          {visible.map((entry) => (
            <LogRow key={entry.id} entry={entry} />
          ))}
        </ol>

        {newCount > 0 && (
          <button
            type="button"
            onClick={jumpToBottom}
            className="border-amber bg-chrome text-warn absolute right-5 bottom-2.5 flex h-[26px] cursor-pointer items-center gap-1.5 rounded-full border px-2.5 text-xs"
          >
            <ArrowDown aria-hidden className="size-3" strokeWidth={2.2} />
            {newCount === 1
              ? "1 nuovo messaggio"
              : `${newCount} nuovi messaggi`}
          </button>
        )}
      </div>
    </>
  );
}

function LogRow({ entry }: { entry: LogEntry }) {
  const level = levelOf(entry);

  return (
    <li className="hover:bg-pill flex min-h-5 items-center gap-3.5 px-4">
      <span className="text-faint w-16 flex-none tabular-nums">
        {timeOf(entry)}
      </span>
      <span className={cn("w-[58px] flex-none", LEVEL_COLOR[level])}>
        {level}
      </span>
      <span title={entry.text} className="text-log-text min-w-0 truncate">
        {entry.text}
      </span>
    </li>
  );
}

function Header({ children }: { children: React.ReactNode }) {
  return (
    <div className="flex h-9 flex-none items-center gap-3 pr-2 pl-4">
      <svg
        viewBox="0 0 24 24"
        fill="none"
        stroke="currentColor"
        strokeWidth={2}
        strokeLinecap="round"
        strokeLinejoin="round"
        aria-hidden
        className="text-subtle size-3.5 flex-none"
      >
        <path d="m5 8 4 4-4 4M12 16h7" />
      </svg>
      <span className="text-[13px] font-semibold">Console</span>
      {children}
    </div>
  );
}

function WindowButtons({ open }: { open: boolean }) {
  return (
    <>
      <Button
        variant="ghost"
        size="icon-sm"
        aria-label={
          open ? "Riduci la console a una barra" : "Espandi la console"
        }
        onClick={() => consoleLayout.setMode(open ? "min" : "open")}
      >
        {open ? <Minus /> : <ChevronUp />}
      </Button>
      <Button
        variant="ghost"
        size="icon-sm"
        aria-label="Chiudi la console"
        onClick={() => consoleLayout.setMode("closed")}
      >
        <X />
      </Button>
    </>
  );
}

/** La maniglia in alto: si trascina (o si usano le frecce) per l'altezza. */
function ResizeGrip({ height }: { height: number }) {
  const onPointerDown = (event: React.PointerEvent<HTMLDivElement>) => {
    event.preventDefault();
    const grip = event.currentTarget;
    const startY = event.clientY;
    const startHeight = height;
    grip.setPointerCapture(event.pointerId);

    const move = (e: PointerEvent) => {
      // Su = più alta: la console cresce verso l'alto.
      const next = startHeight + (startY - e.clientY);
      consoleLayout.setHeight(clampHeight(next, window.innerHeight), false);
    };

    const end = () => {
      grip.removeEventListener("pointermove", move);
      grip.removeEventListener("pointerup", end);
      grip.removeEventListener("pointercancel", end);
      consoleLayout.setHeight(consoleLayout.getSnapshot().height);
    };

    grip.addEventListener("pointermove", move);
    grip.addEventListener("pointerup", end);
    grip.addEventListener("pointercancel", end);
  };

  const onKeyDown = (event: React.KeyboardEvent<HTMLDivElement>) => {
    const step =
      event.key === "ArrowUp"
        ? KEYBOARD_STEP_PX
        : event.key === "ArrowDown"
          ? -KEYBOARD_STEP_PX
          : 0;

    if (step !== 0) {
      event.preventDefault();
      consoleLayout.setHeight(clampHeight(height + step, window.innerHeight));
    }
  };

  return (
    <div
      role="separator"
      aria-orientation="horizontal"
      aria-label="Trascina per ridimensionare la console"
      aria-valuenow={height}
      tabIndex={0}
      onPointerDown={onPointerDown}
      onKeyDown={onKeyDown}
      className="group grid h-2 flex-none cursor-ns-resize touch-none place-items-center"
    >
      <span className="bg-grip group-hover:bg-data group-focus-visible:bg-data h-[3px] w-10 rounded-sm transition-colors" />
    </div>
  );
}
