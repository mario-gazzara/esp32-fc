import { loopLevel } from "./loop";

describe("loopLevel", () => {
  it.each([
    [420, "ok"],
    [699, "ok"],
    [700, "warn"],
    [846, "warn"],
    [900, "danger"],
    [1500, "danger"],
  ] as const)("%i µs → %s", (us, level) => {
    expect(loopLevel(us)).toBe(level);
  });
});
