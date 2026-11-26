import type { Recording } from "../schemas/recording";
import {
  DSHOT_MAX,
  axisCharts,
  controlPeriods,
  downloadFraction,
  droneRecording,
  finishedId,
  formatDuration,
  loopTiming,
  pidSum,
} from "./blackbox";

const axis = (offset: number) => ({
  setpoint: [100 + offset, 200 + offset],
  gyro: [90 + offset, 210 + offset],
  p: [0.1, -0.2],
  i: [0.05, 0.05],
  d: [-0.02, 0.4],
});

const RECORDING: Recording = {
  id: 7,
  rate_hz: 1000,
  output_limit: 0.5,
  time_s: [0, 0.001],
  roll: axis(0),
  pitch: axis(1),
  yaw: axis(2),
  motors: [
    [0.055, 1],
    [0.5, 0.5],
    [0.25, 0.75],
    [0, 0],
  ],
};

const download = (received: number) => ({
  type: "blackbox_download" as const,
  id: 7,
  received,
  total: 3510,
});

const status = (changes: object = {}) => ({
  type: "blackbox_status" as const,
  id: 7,
  samples: 3510,
  capacity: 3650,
  rate_hz: 1000,
  recording: false,
  ...changes,
});

describe("controlPeriods", () => {
  it("µs fra un campione e il precedente, il primo al nominale", () => {
    const recording = { ...RECORDING, time_s: [0, 0.001, 0.0033, 0.0043] };

    expect(controlPeriods(recording)).toEqual([1000, 1000, 2300, 1000]);
  });
});

describe("loopTiming", () => {
  it("il giro più lungo e quanti oltre il 10% del periodo", () => {
    const recording = {
      ...RECORDING,
      time_s: [0, 0.001, 0.0021, 0.0032, 0.0055],
    };

    expect(loopTiming(recording)).toEqual({ maxUs: 2300, late: 1 });
  });

  it("un solo campione: niente giri", () => {
    expect(loopTiming({ ...RECORDING, time_s: [0] })).toEqual({
      maxUs: 0,
      late: 0,
    });
  });
});

describe("axisCharts", () => {
  it("setpoint e gyro, P/I/D, uscita e motori dell'asse scelto", () => {
    const charts = axisCharts(RECORDING, "pitch");

    expect(charts.map((c) => c.key)).toEqual([
      "rate",
      "terms",
      "output",
      "motors",
      "loop",
    ]);
    expect(charts[0].series.map((s) => [s.label, s.values])).toEqual([
      ["Gyro", [91, 211]],
      ["Setpoint", [101, 201]],
    ]);
    expect(charts[1].series.map((s) => s.label)).toEqual(["P", "I", "D"]);
  });

  it("l'uscita ha i limiti del firmware", () => {
    expect(axisCharts(RECORDING, "roll")[2].limit).toBe(0.5);
  });

  it("i motori in gas DShot 0-2000, un colore per motore", () => {
    const motors = axisCharts(RECORDING, "roll")[3];

    expect(motors.series.map((s) => s.values)).toEqual([
      [110, DSHOT_MAX],
      [1000, 1000],
      [500, 1500],
      [0, 0],
    ]);
    expect(motors.series.map((s) => s.slot)).toEqual([1, 2, 3, 4]);
    expect(motors.range).toEqual([0, DSHOT_MAX]);
  });
});

describe("pidSum", () => {
  it("somma P, I e D prima del taglio", () => {
    const sum = pidSum(axis(0));

    expect(sum[0]).toBeCloseTo(0.13);
    expect(sum[1]).toBeCloseTo(0.25);
  });
});

describe("formatDuration", () => {
  it("campioni diviso frequenza, in secondi", () => {
    expect(formatDuration(3510, 1000)).toBe("3.51 s");
    expect(formatDuration(10, 0)).toBe("—");
  });
});

describe("droneRecording", () => {
  it("dice cosa c'è nella RAM del drone", () => {
    expect(droneRecording(null)).toEqual({ kind: "unknown" });
    expect(droneRecording(status({ id: 0, samples: 0 }))).toEqual({
      kind: "none",
    });
    expect(droneRecording(status({ recording: true }))).toEqual({
      kind: "recording",
      id: 7,
    });
    expect(droneRecording(status())).toEqual({
      kind: "stopped",
      id: 7,
      duration: "3.51 s",
    });
  });
});

describe("download", () => {
  it("frazione scaricata e registrazione finita", () => {
    expect(downloadFraction(null)).toBeNull();
    expect(downloadFraction(download(1755))).toBe(0.5);
    expect(finishedId(download(1755))).toBeNull();
    expect(finishedId(download(3510))).toBe(7);
  });
});
