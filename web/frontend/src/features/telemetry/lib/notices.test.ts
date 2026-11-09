import type { RcEvent } from "@/lib/drone/events";

import { imuNotice, radioNotice } from "./notices";

const STREAMS = { imu_hz: 100, rc_hz: 25 };
const RC: RcEvent = {
  type: "rc",
  time_us: 0,
  channels: Array<number>(16).fill(992),
  frames_per_second: 150,
};

describe("imuNotice", () => {
  it("disconnesso non dice niente: c'è già l'invito a collegarsi", () => {
    expect(imuNotice("closed", null, false)).toBeNull();
  });

  it.each([
    ["text", STREAMS, true, "Modalità testo"],
    ["binary", { ...STREAMS, imu_hz: 0 }, false, "Invio IMU spento"],
    ["binary", STREAMS, false, "In attesa dei dati IMU"],
  ] as const)("%s → %s", (mode, streams, hasImu, title) => {
    expect(imuNotice(mode, streams, hasImu)?.title).toBe(title);
  });

  it("con i dati che arrivano non dice niente", () => {
    expect(imuNotice("binary", STREAMS, true)).toBeNull();
  });
});

describe("radioNotice", () => {
  it.each([
    ["text", STREAMS, RC, "Modalità testo"],
    ["binary", { ...STREAMS, rc_hz: 0 }, null, "Invio canali spento"],
    ["binary", STREAMS, null, "In attesa dei canali"],
    [
      "binary",
      STREAMS,
      { ...RC, frames_per_second: 0 },
      "Ricevente non collegata",
    ],
  ] as const)("%s → %s", (mode, streams, rc, title) => {
    expect(radioNotice(mode, streams, rc)?.title).toBe(title);
  });

  it("con i frame che arrivano non dice niente", () => {
    expect(radioNotice("binary", STREAMS, RC)).toBeNull();
  });
});
