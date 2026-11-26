import { CONFIG } from "@/lib/drone/__fixtures__/events";

import {
  chartTop,
  draftOf,
  parseDecimal,
  parseDraft,
  parseWhole,
  sameTuning,
} from "./tuning";

describe("taratura", () => {
  it.each([
    ["0", 250, 0],
    [" 45 ", 250, 45],
    ["250", 250, 250],
    ["2000", 2000, 2000],
  ])("%j fino a %i si legge %i", (text, max, value) => {
    expect(parseWhole(text, max)).toBe(value);
  });

  it.each(["", "251", "-1", "2.5", "abc", "1e2"])(
    "%j non è un P valido",
    (text) => {
      expect(parseWhole(text, 250)).toBeNull();
    }
  );

  it.each([
    ["0", 10, 0],
    ["1.44", 10, 1.44],
    [" .5 ", 10, 0.5],
    ["3.", 10, 3],
    ["0.0159", 0.2, 0.0159],
    ["0.2", 0.2, 0.2],
  ])("%j fino a %d si legge %d", (text, max, value) => {
    expect(parseDecimal(text, max)).toBe(value);
  });

  it.each(["", ".", "0.21", "-0.01", "1,5", "abc", "1e-2"])(
    "%j non è un D valido",
    (text) => {
      expect(parseDecimal(text, 0.2)).toBeNull();
    }
  );

  it("dai valori del drone ai campi, e ritorno", () => {
    const draft = draftOf(CONFIG.tuning);

    expect(draft.pitch).toEqual({
      p: "1.51",
      i: "20.5",
      d: "0.018",
      rate: "600",
    });
    expect(parseDraft(draft)).toEqual(CONFIG.tuning);
  });

  it("senza valori del drone i campi sono vuoti, e non validi", () => {
    const draft = draftOf(null);

    expect(draft.roll).toEqual({ p: "", i: "", d: "", rate: "" });
    expect(parseDraft(draft)).toBeNull();
  });

  it.each([
    ["p", "10.1"],
    ["i", "100.5"],
    ["d", "0.21"],
    ["rate", "2001"],
    ["rate", "400.5"],
  ] as const)("%s a %s rende non valida tutta la taratura", (field, value) => {
    const draft = draftOf(CONFIG.tuning);

    expect(
      parseDraft({ ...draft, yaw: { ...draft.yaw, [field]: value } })
    ).toBeNull();
  });

  it("confronta asse per asse", () => {
    const yaw = CONFIG.tuning.yaw;

    expect(sameTuning(CONFIG.tuning, { ...CONFIG.tuning })).toBe(true);
    for (const change of [{ i: 81 }, { d: 1 }, { rate: 410 }]) {
      const other = { ...CONFIG.tuning, yaw: { ...yaw, ...change } };
      expect(sameTuning(CONFIG.tuning, other)).toBe(false);
    }
  });

  it.each([
    [[670, 600, 400], 700],
    [[200, 200, 200], 200],
    [[0, null, 30], 100],
  ])("il fondo scala del grafico per %j è %i", (rates, top) => {
    expect(chartTop(rates)).toBe(top);
  });
});
