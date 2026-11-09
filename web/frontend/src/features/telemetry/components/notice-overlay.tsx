import { cn } from "@/lib/utils";

import type { Notice } from "../lib/notices";

type Props = {
  notice: Notice;
  /** Copre il pannello con il suo fondo: i valori sotto sarebbero vecchi. */
  cover?: boolean;
};

/** Una scheda al centro del pannello che dice perché mancano i dati. */
export function NoticeOverlay({ notice, cover = false }: Props) {
  return (
    <div
      className={cn(
        "absolute inset-0 flex items-center justify-center p-3",
        cover && "bg-panel/90"
      )}
    >
      <div
        role="status"
        className="border-line-strong bg-panel flex max-w-80 items-center gap-2.5 rounded-lg border px-3.5 py-2.5"
      >
        {notice.waiting ? (
          // Un arco che gira: i dati dovrebbero arrivare a momenti.
          <svg
            viewBox="0 0 24 24"
            fill="none"
            stroke="currentColor"
            strokeWidth={2}
            strokeLinecap="round"
            aria-hidden
            className="text-amber size-5 flex-none animate-spin"
          >
            <path d="M12 3a9 9 0 1 0 9 9" />
          </svg>
        ) : (
          <span className="bg-amber size-2 flex-none rounded-full" />
        )}
        <div className="flex flex-col">
          <span className="font-medium">{notice.title}</span>
          <span className="text-muted-foreground text-xs">{notice.text}</span>
        </div>
      </div>
    </div>
  );
}
