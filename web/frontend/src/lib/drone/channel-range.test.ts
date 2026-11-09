import { widenRange } from "./channel-range";

describe("widenRange", () => {
  it("il primo frame è sia il minimo che il massimo", () => {
    expect(widenRange(null, [992, 172])).toEqual({
      min: [992, 172],
      max: [992, 172],
    });
  });

  it("allarga con i frame successivi", () => {
    const first = widenRange(null, [992, 992]);
    const next = widenRange(first, [1811, 172]);

    expect(next).toEqual({ min: [992, 172], max: [1811, 992] });
  });

  it("ignora i canali mai ricevuti (0)", () => {
    const first = widenRange(null, [0, 992]);
    const next = widenRange(first, [500, 0]);

    expect(next).toEqual({ min: [500, 992], max: [500, 992] });
  });
});
