import { offsetFromCenter, parseDeadband } from "./deadband";

describe("zona morta", () => {
  it.each([
    ["0", 0],
    ["5", 5],
    [" 42 ", 42],
    ["100", 100],
  ])("%j si legge %i", (text, value) => {
    expect(parseDeadband(text)).toBe(value);
  });

  it.each(["", "101", "-1", "2.5", "abc", "1e2"])("%j non è valido", (text) => {
    expect(parseDeadband(text)).toBeNull();
  });

  it.each([
    [992, 0],
    [995, 3],
    [989, -3],
  ])("canale %i è a %i dal centro", (raw, offset) => {
    expect(offsetFromCenter(raw)).toBe(offset);
  });

  it("un canale mai ricevuto non ha scarto", () => {
    expect(offsetFromCenter(0)).toBeNull();
    expect(offsetFromCenter(undefined)).toBeNull();
  });
});
