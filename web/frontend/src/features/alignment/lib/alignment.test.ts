import {
  ARROWS,
  decodeAlignment,
  describeAlignment,
  encodeAlignment,
} from "./alignment";

describe("allineamento IMU", () => {
  it.each([
    [0, "forward", false],
    [1, "right", false],
    [2, "back", false],
    [3, "left", false],
    [4, "forward", true],
    [7, "left", true],
  ] as const)("%i → freccia %s, capovolto %s", (value, arrow, upsideDown) => {
    expect(decodeAlignment(value)).toEqual({ arrow, upsideDown });
    expect(encodeAlignment({ arrow, upsideDown })).toBe(value);
  });

  it("andata e ritorno per tutti gli 8 valori", () => {
    for (let value = 0; value < 8; value++) {
      expect(encodeAlignment(decodeAlignment(value))).toBe(value);
    }
  });

  it("le frecce sono nell'ordine dei bit", () => {
    expect(ARROWS).toEqual(["forward", "right", "back", "left"]);
  });

  it.each([
    [3, "X verso sinistra, faccia in su"],
    [0, "X avanti, faccia in su"],
    [6, "X dietro, capovolto"],
  ])("%i si legge %s", (value, text) => {
    expect(describeAlignment(value)).toBe(text);
  });
});
