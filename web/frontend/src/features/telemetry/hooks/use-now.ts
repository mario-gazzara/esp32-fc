"use client";

import { useEffect, useState } from "react";

/**
 * L'ora attuale (Date.now()), aggiornata ogni `intervalMs`. Null al primo
 * render: sul server e durante l'idratazione non c'è un "adesso" condiviso.
 */
export function useNow(intervalMs: number): number | null {
  const [now, setNow] = useState<number | null>(null);

  useEffect(() => {
    const tick = () => setNow(Date.now());
    const timer = setInterval(tick, intervalMs);
    const first = setTimeout(tick, 0);

    return () => {
      clearInterval(timer);
      clearTimeout(first);
    };
  }, [intervalMs]);

  return now;
}
