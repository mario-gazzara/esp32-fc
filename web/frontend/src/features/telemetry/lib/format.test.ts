import { formatSigned, formatUptime } from "./format";

describe("formatSigned", () => {
  it.each([
    [0.09, 2, "+0.09"],
    [-7.6, 1, "−7.6"],
    [0, 1, "0.0"],
    [-0.001, 2, "0.00"],
  ])("%f con %i cifre → %s", (value, digits, text) => {
    expect(formatSigned(value, digits)).toBe(text);
  });
});

describe("formatUptime", () => {
  it.each([
    [0, "00:00:00"],
    [61_000, "00:01:01"],
    [3_723_000, "01:02:03"],
  ])("%i ms → %s", (ms, text) => {
    expect(formatUptime(ms)).toBe(text);
  });
});
