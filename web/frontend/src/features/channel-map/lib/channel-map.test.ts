import { DEFAULT_CHANNEL_MAP } from "@/lib/drone/channel-map";

import { duplicateChannels, sameMap, stickOrder } from "./channel-map";

describe("mappa canali", () => {
  it("AETR non ha canali doppi", () => {
    expect(duplicateChannels(DEFAULT_CHANNEL_MAP)).toEqual([]);
  });

  it("trova i canali usati due volte, con i comandi", () => {
    expect(
      duplicateChannels({
        roll: 0,
        pitch: 2,
        throttle: 2,
        yaw: 3,
        arm: 0,
        record: 5,
      })
    ).toEqual([
      { channel: 0, roles: ["roll", "arm"] },
      { channel: 2, roles: ["pitch", "throttle"] },
    ]);
  });

  it.each([
    [{ roll: 0, pitch: 1, throttle: 2, yaw: 3, arm: 4, record: 5 }, "AETR"],
    [{ roll: 1, pitch: 2, throttle: 0, yaw: 3, arm: 4, record: 5 }, "TAER"],
    [{ roll: 3, pitch: 2, throttle: 1, yaw: 0, arm: 4, record: 5 }, "RTEA"],
  ])("%o si scrive %s", (map, order) => {
    expect(stickOrder(map)).toBe(order);
  });

  it("uno stick fuori da CH1-CH4: nessun ordine", () => {
    expect(
      stickOrder({ roll: 6, pitch: 1, throttle: 2, yaw: 3, arm: 4, record: 5 })
    ).toBeNull();
  });

  it("confronta due mappe", () => {
    expect(sameMap(DEFAULT_CHANNEL_MAP, { ...DEFAULT_CHANNEL_MAP })).toBe(true);
    expect(
      sameMap(DEFAULT_CHANNEL_MAP, { ...DEFAULT_CHANNEL_MAP, record: 6 })
    ).toBe(false);
  });
});
