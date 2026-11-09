import { AttitudeFilter, type ImuSample, toEulerDegrees } from "./attitude";

const LEVEL = { x: 0, y: 0, z: -1 }; // FRD: z giù, da fermo segna -1 g
const STILL = { x: 0, y: 0, z: 0 };
const NO_GRAVITY = { x: 0, y: 0, z: 0 }; // salta la correzione: solo giroscopio

/** `seconds` di campioni a 1 kHz, tutti uguali. */
function feed(
  filter: AttitudeFilter,
  seconds: number,
  { accel, gyro }: Omit<ImuSample, "timeUs">,
  startUs = 0
): number {
  let timeUs = startUs;

  for (let i = 0; i <= seconds * 1000; i++) {
    filter.update({ timeUs: timeUs >>> 0, accel, gyro });
    timeUs += 1000;
  }

  return timeUs;
}

function tilt(rollDeg: number, pitchDeg: number) {
  // Cosa segna l'accelerometro, in assi FRD, con il drone fermo e inclinato
  // di roll (lato destro giù) e pitch (muso su).
  const r = (rollDeg * Math.PI) / 180;
  const p = (pitchDeg * Math.PI) / 180;

  return {
    x: Math.sin(p),
    y: -Math.sin(r) * Math.cos(p),
    z: -Math.cos(r) * Math.cos(p),
  };
}

describe("AttitudeFilter", () => {
  it("fermo e in piano resta a zero", () => {
    const filter = new AttitudeFilter();
    feed(filter, 2, { accel: LEVEL, gyro: STILL });

    const { roll, pitch, yaw } = filter.euler;
    expect(roll).toBeCloseTo(0, 3);
    expect(pitch).toBeCloseTo(0, 3);
    expect(yaw).toBeCloseTo(0, 3);
  });

  it("parte già inclinato come dice l'accelerometro", () => {
    const filter = new AttitudeFilter();
    filter.update({ timeUs: 0, accel: tilt(30, -20), gyro: STILL });

    expect(filter.euler.roll).toBeCloseTo(30, 3);
    expect(filter.euler.pitch).toBeCloseTo(-20, 3);
  });

  it.each([
    ["rollio", { x: 90, y: 0, z: 0 }, "roll"],
    ["beccheggio", { x: 0, y: 90, z: 0 }, "pitch"],
    ["imbardata", { x: 0, y: 0, z: 90 }, "yaw"],
  ] as const)(
    "integra il giroscopio: 90 °/s per mezzo secondo = 45° di %s",
    (_, gyro, angle) => {
      const filter = new AttitudeFilter();
      filter.update({ timeUs: 0, accel: LEVEL, gyro: STILL });
      feed(filter, 0.5, { accel: NO_GRAVITY, gyro }, 1000);

      expect(filter.euler[angle]).toBeCloseTo(45, 0);
    }
  );

  it("l'imbardata si muove anche con la correzione della gravità attiva", () => {
    const filter = new AttitudeFilter();
    feed(filter, 1, { accel: LEVEL, gyro: { x: 0, y: 0, z: 90 } });

    expect(filter.euler.yaw).toBeCloseTo(90, 0);
  });

  it("senza giroscopio converge piano piano verso la gravità", () => {
    const filter = new AttitudeFilter();
    filter.update({ timeUs: 0, accel: LEVEL, gyro: STILL });

    const t = feed(filter, 0.2, { accel: tilt(30, 0), gyro: STILL }, 1000);
    const early = filter.euler.roll;
    feed(filter, 5, { accel: tilt(30, 0), gyro: STILL }, t);

    expect(early).toBeGreaterThan(0);
    expect(early).toBeLessThan(25);
    expect(filter.euler.roll).toBeCloseTo(30, 0);
  });

  it("corregge la deriva di un giroscopio storto (non in imbardata)", () => {
    const filter = new AttitudeFilter();
    // Offset di 2 °/s non tolto: senza correzione sarebbero 20° in 10 s.
    feed(filter, 10, { accel: LEVEL, gyro: { x: 2, y: 0, z: 0 } });

    expect(Math.abs(filter.euler.roll)).toBeLessThan(3);
  });

  it("micros() che riparte da zero non dà salti", () => {
    const filter = new AttitudeFilter();
    feed(
      filter,
      1,
      { accel: NO_GRAVITY, gyro: { x: 0, y: 0, z: 90 } },
      0xffff_0000
    );

    expect(filter.euler.yaw).toBeCloseTo(90, 0);
  });

  it("un buco nei dati non viene integrato", () => {
    const filter = new AttitudeFilter();
    filter.update({ timeUs: 0, accel: LEVEL, gyro: STILL });
    filter.update({
      timeUs: 3_000_000,
      accel: NO_GRAVITY,
      gyro: { x: 0, y: 0, z: 90 },
    });

    expect(filter.euler.yaw).toBeCloseTo(0, 3);
  });

  it("reset azzera l'imbardata e tiene l'inclinazione", () => {
    const filter = new AttitudeFilter();
    feed(filter, 1, { accel: tilt(10, 0), gyro: { x: 0, y: 0, z: 45 } });

    filter.reset();

    expect(filter.euler.yaw).toBeCloseTo(0, 3);
    expect(filter.euler.roll).toBeCloseTo(10, 3);
  });
});

describe("toEulerDegrees", () => {
  it("il quaternione identità è tutto a zero", () => {
    const { roll, pitch, yaw } = toEulerDegrees({ w: 1, x: 0, y: 0, z: 0 });

    expect([roll, pitch, yaw]).toEqual([0, 0, 0].map(() => expect.closeTo(0)));
  });
});
