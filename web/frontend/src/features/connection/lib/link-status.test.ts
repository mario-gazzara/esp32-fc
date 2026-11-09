import type { LinkState } from "@/lib/drone/events";

import { linkStatus } from "./link-status";

const link = (mode: LinkState["mode"]): LinkState => ({
  type: "link",
  mode,
  port: mode === "closed" ? null : "/dev/cu.usbserial-0001",
  firmware:
    mode === "binary" ? { protocol_version: 1, name: "alphaflight-fc" } : null,
  error: null,
});

describe("linkStatus", () => {
  it.each([
    ["open", "binary", "connected", "Collegato", "Binario v1"],
    ["open", "text", "text", "Modalità testo", "Testo"],
    ["open", "closed", "disconnected", "Disconnesso", "Disconnesso"],
    ["closed", "closed", "backend", "Backend spento", "Backend spento"],
    ["connecting", "closed", "backend", "Backend spento", "Backend spento"],
  ] as const)(
    "socket %s, drone %s → %s",
    (socket, mode, kind, label, short) => {
      expect(linkStatus(socket, link(mode))).toMatchObject({
        kind,
        label,
        short,
      });
    }
  );
});
