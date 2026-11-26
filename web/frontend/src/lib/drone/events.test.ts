import {
  BLACKBOX_DOWNLOAD,
  BLACKBOX_STATUS,
  CONFIG,
  IMU,
  LINK_BINARY,
  LOG_FRAME,
  RC,
  STATUS,
} from "./__fixtures__/events";
import { droneEventSchema } from "./events";

describe("droneEventSchema", () => {
  it.each([
    LINK_BINARY,
    IMU,
    RC,
    STATUS,
    LOG_FRAME,
    CONFIG,
    BLACKBOX_STATUS,
    BLACKBOX_DOWNLOAD,
  ])("accetta i messaggi del backend: $type", (message) => {
    expect(droneEventSchema.parse(message)).toEqual(message);
  });

  it("rifiuta un tipo che non conosce", () => {
    expect(droneEventSchema.safeParse({ type: "gps" }).success).toBe(false);
  });

  it("rifiuta un allineamento fuori dagli 8 possibili", () => {
    expect(
      droneEventSchema.safeParse({ ...CONFIG, alignment: 8 }).success
    ).toBe(false);
  });

  it.each(["deadband", "yaw_deadband"])(
    "rifiuta %s fuori da 0-100",
    (field) => {
      expect(
        droneEventSchema.safeParse({ ...CONFIG, [field]: 101 }).success
      ).toBe(false);
      expect(
        droneEventSchema.safeParse({ ...CONFIG, [field]: -1 }).success
      ).toBe(false);
    }
  );

  it("rifiuta un config senza la zona morta", () => {
    expect(
      droneEventSchema.safeParse({ type: "config", alignment: 3 }).success
    ).toBe(false);
  });

  it.each([-1, 16, 2.5])("rifiuta il canale %d nella mappa", (channel) => {
    expect(
      droneEventSchema.safeParse({
        ...CONFIG,
        channel_map: { ...CONFIG.channel_map, arm: channel },
      }).success
    ).toBe(false);
  });

  it("rifiuta due comandi sullo stesso canale", () => {
    expect(
      droneEventSchema.safeParse({
        ...CONFIG,
        channel_map: { ...CONFIG.channel_map, arm: CONFIG.channel_map.roll },
      }).success
    ).toBe(false);
  });

  it.each([
    { p: 10.01, i: 19.6, d: 0.0159, rate: 670 },
    { p: -1, i: 19.6, d: 0.0159, rate: 670 },
    { p: 1.44, i: 100.1, d: 0.0159, rate: 670 },
    { p: 1.44, i: 19.6, d: 0.21, rate: 670 },
    { p: 1.44, i: 19.6, d: 0.0159, rate: 2001 },
    { p: 1.44, i: 19.6, d: 0.0159, rate: 670.5 },
    { p: 1.44, rate: 670 },
  ])("rifiuta la taratura del roll $p/$i/$d / $rate", (roll) => {
    expect(
      droneEventSchema.safeParse({
        ...CONFIG,
        tuning: { ...CONFIG.tuning, roll },
      }).success
    ).toBe(false);
  });

  it("rifiuta un campo del tipo sbagliato", () => {
    expect(droneEventSchema.safeParse({ ...IMU, time_us: "42" }).success).toBe(
      false
    );
  });
});
