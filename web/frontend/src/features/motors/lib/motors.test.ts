import { MOTORS, MOTORS_FROM_ABOVE } from "./motors";

describe("motori", () => {
  it("le diagonali girano nello stesso verso, le altre coppie no", () => {
    const spin = (label: string) =>
      MOTORS.find((motor) => motor.label === label)?.spin;

    expect(spin("M1")).toBe(spin("M4"));
    expect(spin("M2")).toBe(spin("M3"));
    expect(spin("M1")).not.toBe(spin("M2"));
  });

  it("dall'alto: davanti sinistra, davanti destra, dietro sinistra, dietro destra", () => {
    expect(MOTORS_FROM_ABOVE.map((motor) => motor.label)).toEqual([
      "M4",
      "M2",
      "M3",
      "M1",
    ]);
  });
});
