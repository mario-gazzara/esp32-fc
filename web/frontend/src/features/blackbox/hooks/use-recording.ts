"use client";

import { useEffect, useState } from "react";

import { useDrone } from "@/hooks/use-drone";
import { ApiError } from "@/lib/api/client";

import { finishedId } from "../lib/blackbox";
import type { Recording } from "../schemas/recording";
import { blackboxService } from "../services/blackbox.service";

type RecordingState = {
  recording: Recording | null;
  error: string | null;
};

/**
 * L'ultima registrazione scaricata dal backend: all'apertura della pagina e
 * ogni volta che finisce uno scaricamento.
 */
export function useRecording(): RecordingState {
  const finished = useDrone((s) => finishedId(s.blackboxDownload));
  const [state, setState] = useState<RecordingState>({
    recording: null,
    error: null,
  });

  useEffect(() => {
    let cancelled = false;

    blackboxService
      .get()
      .then(({ recording }) => {
        if (!cancelled) setState({ recording, error: null });
      })
      .catch((cause: unknown) => {
        if (cancelled) return;
        const message =
          cause instanceof ApiError ? cause.message : String(cause);
        setState((previous) => ({ ...previous, error: message }));
      });

    return () => {
      cancelled = true;
    };
  }, [finished]);

  return state;
}
