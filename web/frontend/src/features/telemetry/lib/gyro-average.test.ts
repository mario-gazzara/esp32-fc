import { GyroAverage, isCalibrationLog } from "./gyro-average";

describe("media del gyro", () => {
  it("senza campioni non c'è", () => {
    expect(new GyroAverage().mean()).toBeNull();
  });

  it("media dell'ultimo secondo, i più vecchi escono", () => {
    const average = new GyroAverage();
    average.push(0, { x: 10, y: 0, z: 0 });
    average.push(600_000, { x: 1, y: 2, z: -1 });
    average.push(1_200_000, { x: 3, y: 0, z: 1 });

    expect(average.mean()).toEqual({ x: 2, y: 1, z: 0 });
  });

  it("riparte se il drone si riavvia", () => {
    const average = new GyroAverage();
    average.push(5_000_000, { x: 10, y: 10, z: 10 });
    average.push(1_000, { x: 1, y: 2, z: 3 });

    expect(average.mean()).toEqual({ x: 1, y: 2, z: 3 });
  });

  it.each([
    ["Calibrazione gyro: non muovere il drone (2 s)...", true],
    ["Offset gyro [dps]: x=-2.45 y=5.61 z=-0.71 (deviazione 0.09)", true],
    ["Gyro di nuovo ok dopo 5 letture fallite", false],
  ])("%j è un log della calibrazione: %s", (text, expected) => {
    expect(isCalibrationLog(text)).toBe(expected);
  });
});
