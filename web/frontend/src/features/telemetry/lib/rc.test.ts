import { CHANNEL_FUNCTIONS, crsfToUs, usPosition } from "./rc";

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

describe("CHANNEL_FUNCTIONS", () => {
  it("stick in ordine AETR, poi AUX1-AUX12", () => {
    expect(CHANNEL_FUNCTIONS).toHaveLength(16);
    expect(CHANNEL_FUNCTIONS.slice(0, 5)).toEqual([
      "Rollio",
      "Beccheggio",
      "Gas",
      "Imbardata",
      "AUX1",
    ]);
    expect(CHANNEL_FUNCTIONS[15]).toBe("AUX12");
  });
});
