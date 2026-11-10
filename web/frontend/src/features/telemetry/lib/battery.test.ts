import { CELLS, batteryReading } from "./battery";

describe("batteryReading", () => {
  it("6S carica: 4,2 V per cella, barra piena", () => {
    const reading = batteryReading(25200);

    expect(reading?.volts).toBeCloseTo(25.2, 6);
    expect(reading?.cellVolts).toBeCloseTo(4.2, 6);
    expect(reading?.level).toBe("ok");
    expect(reading?.fraction).toBeCloseTo(1, 6);
  });

  it("si comincia a preoccuparsi sotto i 3,7 V per cella", () => {
    expect(batteryReading(3.69 * CELLS * 1000)?.level).toBe("warn");
  });

  it("sotto i 3,5 V per cella è ora di atterrare", () => {
    expect(batteryReading(3.49 * CELLS * 1000)?.level).toBe("danger");
  });

  it("la barra non va sotto zero né oltre il pieno", () => {
    expect(batteryReading(3.0 * CELLS * 1000)?.fraction).toBe(0);
    expect(batteryReading(4.35 * CELLS * 1000)?.fraction).toBe(1);
  });

  it("solo USB, il partitore legge quasi zero: nessuna batteria", () => {
    expect(batteryReading(0)).toBeNull();
    // 142 mV sul pin × 11: il fondo scala dell'ADC, non una batteria.
    expect(batteryReading(1562)).toBeNull();
  });
});
