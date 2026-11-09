import {
  DEFAULT_LAYOUT,
  MIN_HEIGHT,
  clampHeight,
  parseLayout,
} from "./console-layout";

describe("clampHeight", () => {
  it("non scende sotto il minimo", () => {
    expect(clampHeight(10)).toBe(MIN_HEIGHT);
  });

  it("non supera il 60% della finestra", () => {
    expect(clampHeight(900, 900)).toBe(540);
  });

  it("dentro i limiti resta com'è", () => {
    expect(clampHeight(236.4, 900)).toBe(236);
  });
});

describe("parseLayout", () => {
  it("niente di salvato → default", () => {
    expect(parseLayout(null)).toEqual(DEFAULT_LAYOUT);
  });

  it("legge quello salvato", () => {
    expect(parseLayout('{"mode":"min","height":300}')).toEqual({
      mode: "min",
      height: 300,
    });
  });

  it.each(["non è json", '{"mode":"grande","height":300}', "[]"])(
    "un valore rovinato (%s) → default",
    (raw) => {
      expect(parseLayout(raw)).toEqual(DEFAULT_LAYOUT);
    }
  );

  it("un'altezza assurda viene riportata nei limiti", () => {
    expect(parseLayout('{"mode":"open","height":5}').height).toBe(MIN_HEIGHT);
  });
});
