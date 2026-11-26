import { channelFunctions, crsfToUs, usPosition } from "./rc";

describe("crsfToUs", () => {
  it.each([
    [172, 988],
    [992, 1500],
    [1811, 2012],
  ])("%i grezzo → %i µs", (raw, us) => {
    expect(crsfToUs(raw)).toBe(us);
  });

  it("0 vuol dire mai ricevuto", () => {
    expect(crsfToUs(0)).toBeNull();
  });
});

describe("usPosition", () => {
  it.each([
    [988, 0],
    [1500, 0.5],
    [2012, 1],
    [900, 0],
    [2100, 1],
  ])("%i µs → %f", (us, position) => {
    expect(usPosition(us)).toBeCloseTo(position);
  });
});

describe("channelFunctions", () => {
  const names = (map: Parameters<typeof channelFunctions>[0]) =>
    channelFunctions(map).map((f) => f.name);

  it("AETR: stick, armamento su CH5, registrazione su CH6, poi AUX3-AUX12", () => {
    const functions = names({
      roll: 0,
      pitch: 1,
      throttle: 2,
      yaw: 3,
      arm: 4,
      record: 5,
    });

    expect(functions).toHaveLength(16);
    expect(functions.slice(0, 6)).toEqual([
      "Rollio",
      "Beccheggio",
      "Gas",
      "Imbardata",
      "Armamento",
      "Registrazione",
    ]);
    expect(functions[15]).toBe("AUX12");
  });

  it("segue la mappa: TAER, armamento su CH8", () => {
    const functions = channelFunctions({
      roll: 1,
      pitch: 2,
      throttle: 0,
      yaw: 3,
      arm: 7,
      record: 8,
    });

    expect(functions.slice(0, 5).map((f) => f.name)).toEqual([
      "Gas",
      "Rollio",
      "Beccheggio",
      "Imbardata",
      "AUX1",
    ]);
    expect(functions[7]).toEqual({ name: "Armamento", role: "arm" });
    expect(functions[8]).toEqual({ name: "Registrazione", role: "record" });
    expect(functions[4].role).toBeNull();
  });

  it("uno dei primi quattro non usato è libero", () => {
    expect(
      names({ roll: 6, pitch: 1, throttle: 2, yaw: 3, arm: 4, record: 5 })[0]
    ).toBe("Libero");
  });
});
