import {
  CONFIG,
  IMU,
  LINK_BINARY,
  LOG_FRAME,
  RC,
  STATUS,
} from "./__fixtures__/events";
import { droneEventSchema } from "./events";

describe("droneEventSchema", () => {
  it.each([LINK_BINARY, IMU, RC, STATUS, LOG_FRAME, CONFIG])(
    "accetta i messaggi del backend: $type",
    (message) => {
      expect(droneEventSchema.parse(message)).toEqual(message);
    }
  );

  it("rifiuta un tipo che non conosce", () => {
    expect(droneEventSchema.safeParse({ type: "gps" }).success).toBe(false);
  });

  it("rifiuta un allineamento fuori dagli 8 possibili", () => {
    expect(
      droneEventSchema.safeParse({ ...CONFIG, alignment: 8 }).success
    ).toBe(false);
  });

  it("rifiuta un campo del tipo sbagliato", () => {
    expect(droneEventSchema.safeParse({ ...IMU, time_us: "42" }).success).toBe(
      false
    );
  });
});
