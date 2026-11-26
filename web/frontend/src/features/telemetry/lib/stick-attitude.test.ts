import { toEulerDegrees } from "./attitude";
import {
  MAX_ANGLE_DEG,
  MAX_YAW_RATE_DPS,
  StickAttitude,
  fromEulerDegrees,
  sticksFromChannels,
} from "./stick-attitude";

const CENTER = 992;
const HIGH = 1811;
const LOW = 172;

/** Canali AETR: rollio, beccheggio, gas, imbardata. */
function channels(roll: number, pitch: number, yaw: number): number[] {
  return [roll, pitch, LOW, yaw, ...Array<number>(12).fill(CENTER)];
}

/** `seconds` di pacchetti a 50 Hz, tutti uguali. */
function feed(
  attitude: StickAttitude,
  seconds: number,
  values: number[],
  startUs = 0
): number {
  let timeUs = startUs;

  for (let i = 0; i < seconds * 50; i++) {
    attitude.update({ timeUs, channels: values });
    timeUs += 20_000;
  }

  return timeUs;
}

describe("sticksFromChannels", () => {
  it("va da -1 a 1 con lo zero al centro", () => {
    expect(sticksFromChannels(channels(HIGH, LOW, CENTER))).toEqual({
      roll: 1,
      pitch: -1,
      yaw: 0,
    });
  });

  it("ignora le piccole imprecisioni dello stick al centro", () => {
    expect(
      sticksFromChannels(channels(CENTER + 5, CENTER - 5, CENTER + 8))
    ).toEqual({ roll: 0, pitch: 0, yaw: 0 });
  });

  it("legge gli stick dai canali della mappa", () => {
    // TAER: gas su CH1, rollio CH2, beccheggio CH3, imbardata CH4.
    const map = { roll: 1, pitch: 2, throttle: 0, yaw: 3, arm: 4, record: 5 };

    expect(sticksFromChannels([CENTER, HIGH, LOW, CENTER], map)).toEqual({
      roll: 1,
      pitch: -1,
      yaw: 0,
    });
  });

  it("senza canali ricevuti non dice niente", () => {
    expect(sticksFromChannels(channels(0, 0, 0))).toBeNull();
    expect(sticksFromChannels([])).toBeNull();
  });
});

describe("StickAttitude", () => {
  it("stick al centro: in piano, muso davanti", () => {
    const attitude = new StickAttitude();
    feed(attitude, 1, channels(CENTER, CENTER, CENTER));

    const { roll, pitch, yaw } = attitude.euler;
    expect(roll).toBeCloseTo(0, 3);
    expect(pitch).toBeCloseTo(0, 3);
    expect(yaw).toBeCloseTo(0, 3);
  });

  it("rollio a destra: lato destro giù, fino all'angolo massimo", () => {
    const attitude = new StickAttitude();
    feed(attitude, 1, channels(CENTER, CENTER, CENTER));
    feed(attitude, 1, channels(HIGH, CENTER, CENTER), 1_020_000);

    expect(attitude.euler.roll).toBeCloseTo(MAX_ANGLE_DEG, 1);
  });

  it("beccheggio in avanti: muso giù", () => {
    const attitude = new StickAttitude();
    feed(attitude, 1, channels(CENTER, HIGH, CENTER));

    expect(attitude.euler.pitch).toBeCloseTo(-MAX_ANGLE_DEG, 1);
  });

  it("l'inclinazione arriva in modo morbido, non di colpo", () => {
    const attitude = new StickAttitude();
    feed(attitude, 0.2, channels(CENTER, CENTER, CENTER));
    attitude.update({
      timeUs: 220_000,
      channels: channels(CENTER, LOW, CENTER),
    });

    const { pitch } = attitude.euler;
    expect(pitch).toBeGreaterThan(0);
    expect(pitch).toBeLessThan(MAX_ANGLE_DEG / 2);
  });

  it("imbardata a destra: il muso gira finché lo stick resta spostato", () => {
    const attitude = new StickAttitude();
    attitude.update({ timeUs: 0, channels: channels(CENTER, CENTER, CENTER) });
    feed(attitude, 0.5, channels(CENTER, CENTER, HIGH), 20_000);

    expect(attitude.euler.yaw).toBeCloseTo(MAX_YAW_RATE_DPS * 0.5, 0);
  });

  it("l'imbardata fa il giro: dopo 180° si passa a -180°", () => {
    const attitude = new StickAttitude();
    attitude.update({ timeUs: 0, channels: channels(CENTER, CENTER, CENTER) });
    feed(attitude, 1, channels(CENTER, CENTER, HIGH), 20_000);

    // 200° a destra = 160° a sinistra.
    expect(attitude.euler.yaw).toBeCloseTo(200 - 360, 0);
  });

  it("reset rimette il muso davanti", () => {
    const attitude = new StickAttitude();
    attitude.update({ timeUs: 0, channels: channels(CENTER, CENTER, CENTER) });
    const end = feed(attitude, 0.3, channels(CENTER, CENTER, HIGH), 20_000);

    attitude.reset();
    attitude.update({
      timeUs: end,
      channels: channels(CENTER, CENTER, CENTER),
    });

    expect(attitude.euler.yaw).toBeCloseTo(0, 3);
  });

  it("dopo una pausa lunga dello stream non fa salti", () => {
    const attitude = new StickAttitude();
    attitude.update({ timeUs: 0, channels: channels(CENTER, CENTER, HIGH) });
    attitude.update({
      timeUs: 3_000_000,
      channels: channels(CENTER, CENTER, HIGH),
    });

    expect(attitude.euler.yaw).toBeCloseTo(0, 3);
  });
});

describe("fromEulerDegrees", () => {
  it("è l'inverso di toEulerDegrees", () => {
    const angles = { roll: 20, pitch: -30, yaw: 120 };
    const back = toEulerDegrees(fromEulerDegrees(angles));

    expect(back.roll).toBeCloseTo(angles.roll, 6);
    expect(back.pitch).toBeCloseTo(angles.pitch, 6);
    expect(back.yaw).toBeCloseTo(angles.yaw, 6);
  });
});
