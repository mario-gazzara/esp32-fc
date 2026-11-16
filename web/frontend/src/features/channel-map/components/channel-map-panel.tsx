"use client";

import { useState } from "react";

import { Button } from "@/components/ui/button";
import { NativeSelect } from "@/components/ui/native-select";
import {
  Panel,
  PanelHeader,
  PanelSpacer,
  PanelTitle,
} from "@/components/ui/panel";
import { useDrone } from "@/hooks/use-drone";
import { ApiError } from "@/lib/api/client";
import { DEFAULT_CHANNEL_MAP } from "@/lib/drone/channel-map";
import { droneStore } from "@/lib/drone/drone-store";
import type { ChannelMap } from "@/lib/drone/events";

import {
  CHANNEL_OPTIONS,
  ROLES,
  ROLE_LABELS,
  type Role,
  duplicateChannels,
  sameMap,
} from "../lib/channel-map";
import { channelMapService } from "../services/channel-map.service";

type SaveState =
  | { kind: "idle" }
  | { kind: "saving" }
  | { kind: "saved" }
  | { kind: "error"; message: string };

const describeMap = (map: ChannelMap) =>
  ROLES.map((role) => `${ROLE_LABELS[role]} CH${map[role] + 1}`).join(" · ");

/**
 * Su quale canale arriva ogni comando. Mostra la mappa del drone; quella
 * scelta qui resta una bozza finché non si preme "Salva sul drone".
 */
export function ChannelMapPanel({ className }: { className?: string }) {
  const current = useDrone((s) => s.channelMap);
  const mode = useDrone((s) => s.link.mode);

  // null: nessuna modifica, si segue la mappa del drone.
  const [draft, setDraft] = useState<ChannelMap | null>(null);
  const [save, setSave] = useState<SaveState>({ kind: "idle" });

  const binary = mode === "binary";
  const shown = draft ?? current;
  const duplicates = draft === null ? [] : duplicateChannels(draft);
  const changed =
    draft !== null && (current === null || !sameMap(draft, current));

  const edit = (changes: Partial<ChannelMap>) => {
    setDraft({ ...(shown ?? DEFAULT_CHANNEL_MAP), ...changes });
    setSave({ kind: "idle" });
  };

  const submit = async () => {
    if (draft === null) return;
    setSave({ kind: "saving" });

    try {
      const saved = await channelMapService.set(draft);

      // Non aspettiamo il prossimo messaggio del drone per mostrarla.
      droneStore.applyConfig({ channelMap: saved });
      setDraft(null);
      setSave({ kind: "saved" });
    } catch (cause) {
      setSave({
        kind: "error",
        message: cause instanceof ApiError ? cause.message : String(cause),
      });
    }
  };

  return (
    <Panel className={className}>
      <PanelHeader>
        <PanelTitle>Mappa canali</PanelTitle>
        <PanelSpacer />
        <Button
          variant="quiet"
          size="sm"
          disabled={!binary}
          onClick={() => edit(DEFAULT_CHANNEL_MAP)}
        >
          AETR (predefinito)
        </Button>
      </PanelHeader>

      <div className="flex flex-col gap-4 p-4">
        <p className="text-subtle text-xs text-pretty">
          Su quale canale della radio arriva ogni comando. Muovi uno stick o un
          interruttore: il valore accanto al canale giusto cambia.
        </p>

        <div className="grid grid-cols-[88px_minmax(0,1fr)_48px] items-center gap-x-3 gap-y-2">
          {ROLES.map((role) => (
            <RoleRow
              key={role}
              role={role}
              channel={shown?.[role] ?? null}
              disabled={!binary}
              onChange={(channel) => edit({ [role]: channel })}
            />
          ))}
        </div>

        <div className="border-line bg-well flex flex-col gap-1 rounded-md border px-3 py-2 text-xs">
          <span className="text-muted-foreground">Sul drone adesso</span>
          <span className="font-mono">
            {current === null ? "non ancora comunicata" : describeMap(current)}
          </span>
          {duplicates.map(({ channel, roles }) => (
            <span key={channel} className="text-danger">
              CH{channel + 1} è usato da{" "}
              {roles.map((role) => ROLE_LABELS[role]).join(" e ")}: ogni comando
              vuole un canale suo.
            </span>
          ))}
          {changed && duplicates.length === 0 && (
            <span className="text-warn">Da salvare: {describeMap(draft)}</span>
          )}
        </div>

        <div className="flex flex-wrap items-center gap-2">
          <Button
            disabled={
              !binary ||
              !changed ||
              duplicates.length > 0 ||
              save.kind === "saving"
            }
            onClick={() => void submit()}
          >
            {save.kind === "saving" ? "Salvataggio…" : "Salva sul drone"}
          </Button>
          {draft !== null && (
            <Button
              variant="ghost"
              size="sm"
              onClick={() => {
                setDraft(null);
                setSave({ kind: "idle" });
              }}
            >
              Annulla
            </Button>
          )}
          {save.kind === "saved" && (
            <span role="status" className="text-ok text-xs">
              Salvato sul drone.
            </span>
          )}
          {save.kind === "error" && (
            <span role="alert" className="text-danger text-xs">
              {save.message}
            </span>
          )}
        </div>
      </div>
    </Panel>
  );
}

type RoleRowProps = {
  role: Role;
  channel: number | null;
  disabled: boolean;
  onChange: (channel: number) => void;
};

function RoleRow({ role, channel, disabled, onChange }: RoleRowProps) {
  const id = `channel-map-${role}`;
  // Il valore grezzo CRSF del canale scelto, dal vivo. 0 = mai ricevuto.
  const raw = useDrone((s) =>
    channel === null ? 0 : (s.rc?.channels[channel] ?? 0)
  );

  return (
    <>
      <label htmlFor={id} className="text-muted-foreground text-xs">
        {ROLE_LABELS[role]}
      </label>
      <NativeSelect
        id={id}
        value={channel ?? ""}
        disabled={disabled}
        onChange={(event) => onChange(Number(event.target.value))}
      >
        {channel === null && (
          <option value="" disabled>
            —
          </option>
        )}
        {CHANNEL_OPTIONS.map((option) => (
          <option key={option.value} value={option.value}>
            {option.label}
          </option>
        ))}
      </NativeSelect>
      <span className="text-right font-mono text-xs tabular-nums">
        {raw === 0 ? "—" : raw}
      </span>
    </>
  );
}
