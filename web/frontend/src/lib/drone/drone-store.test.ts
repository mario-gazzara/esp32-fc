import {
  BATTERY,
  BLACKBOX_DOWNLOAD,
  BLACKBOX_STATUS,
  CONFIG,
  IMU,
  LINK_BINARY,
  LOG_FRAME,
  RC,
  STATUS,
} from "./__fixtures__/events";
import { DroneStore, channelMapOf } from "./drone-store";
import { type DroneEvent, droneEventSchema } from "./events";

const event = (raw: unknown): DroneEvent => droneEventSchema.parse(raw);

/** Uno store che avvisa quando glielo diciamo noi, al posto del fotogramma. */
function manualStore(maxLogs?: number) {
  const pending: (() => void)[] = [];
  const store = new DroneStore((flush) => pending.push(flush), maxLogs);
  const frame = () => pending.splice(0).forEach((flush) => flush());

  return { store, frame };
}

describe("DroneStore", () => {
  it("applica gli eventi allo snapshot", () => {
    const { store } = manualStore();

    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(IMU));
    store.dispatch(event(STATUS));
    store.dispatch(event(BATTERY));

    const snapshot = store.getSnapshot();
    expect(snapshot.link.mode).toBe("binary");
    expect(snapshot.imu?.time_us).toBe(42);
    expect(snapshot.status?.imu_reads).toBe(1000);
    expect(snapshot.battery?.voltage_mv).toBe(24350);
  });

  it("avvisa i componenti una volta per fotogramma, non per evento", () => {
    const { store, frame } = manualStore();
    const listener = vi.fn();
    store.subscribe(listener);

    for (let i = 0; i < 100; i++) {
      store.dispatch(event({ ...IMU, time_us: i }));
    }
    frame();

    expect(listener).toHaveBeenCalledTimes(1);
    expect(store.getSnapshot().imu?.time_us).toBe(99);
  });

  it("passa ogni campione IMU a onImu, senza aspettare il fotogramma", () => {
    const { store } = manualStore();
    const samples: number[] = [];
    store.onImu((imu) => samples.push(imu.time_us));

    for (let i = 0; i < 5; i++) {
      store.dispatch(event({ ...IMU, time_us: i }));
    }

    expect(samples).toEqual([0, 1, 2, 3, 4]);
  });

  it("passa ogni pacchetto dei canali a onRc, senza aspettare il fotogramma", () => {
    const { store } = manualStore();
    const packets: number[] = [];
    store.onRc((rc) => packets.push(rc.time_us));

    for (let i = 0; i < 3; i++) {
      store.dispatch(event({ ...RC, time_us: i }));
    }

    expect(packets).toEqual([0, 1, 2]);
  });

  it("lo snapshot resta lo stesso oggetto finché non cambia niente", () => {
    const { store } = manualStore();

    expect(store.getSnapshot()).toBe(store.getSnapshot());
  });

  it("tiene solo gli ultimi messaggi della console", () => {
    const { store } = manualStore(3);

    for (let i = 0; i < 5; i++) {
      store.dispatch(event({ ...LOG_FRAME, text: `msg ${i}` }));
    }

    expect(store.getSnapshot().logs.map((log) => log.text)).toEqual([
      "msg 2",
      "msg 3",
      "msg 4",
    ]);
  });

  it("senza backend il collegamento risulta chiuso", () => {
    const { store } = manualStore();
    store.dispatch(event(LINK_BINARY));

    store.setSocket("closed");

    expect(store.getSnapshot().link.mode).toBe("closed");
  });

  it("ricorda le impostazioni mandate dal drone", () => {
    const { store } = manualStore();
    expect(store.getSnapshot().alignment).toBeNull();
    expect(store.getSnapshot().deadband).toBeNull();
    expect(store.getSnapshot().yawDeadband).toBeNull();

    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(CONFIG));

    expect(store.getSnapshot().alignment).toBe(3);
    expect(store.getSnapshot().deadband).toBe(5);
    expect(store.getSnapshot().yawDeadband).toBe(8);
    expect(store.getSnapshot().channelMap).toEqual(CONFIG.channel_map);
    expect(channelMapOf(store.getSnapshot())).toEqual(CONFIG.channel_map);
    expect(store.getSnapshot().tuning).toEqual(CONFIG.tuning);
  });

  it("senza config la mappa dei canali è AETR, arm su CH5", () => {
    const { store } = manualStore();

    expect(channelMapOf(store.getSnapshot())).toEqual({
      roll: 0,
      pitch: 1,
      throttle: 2,
      yaw: 3,
      arm: 4,
      record: 5,
    });
  });

  it("applyConfig cambia solo i campi passati", () => {
    const { store } = manualStore();
    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(CONFIG));

    store.applyConfig({ deadband: 12 });

    expect(store.getSnapshot().deadband).toBe(12);
    expect(store.getSnapshot().yawDeadband).toBe(8);
    expect(store.getSnapshot().alignment).toBe(3);
  });

  it("disconnettendo dimentica i valori della connessione", () => {
    const { store } = manualStore();
    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(IMU));
    store.dispatch(event(RC));
    store.dispatch(event(CONFIG));

    store.dispatch(event({ ...LINK_BINARY, mode: "closed", firmware: null }));

    const snapshot = store.getSnapshot();
    expect(snapshot.imu).toBeNull();
    expect(snapshot.rc).toBeNull();
    expect(snapshot.rcRange).toBeNull();
    expect(snapshot.alignment).toBeNull();
    expect(snapshot.deadband).toBeNull();
    expect(snapshot.yawDeadband).toBeNull();
    expect(snapshot.channelMap).toBeNull();
    expect(snapshot.tuning).toBeNull();
  });

  it("lo stesso stato del collegamento, ripetuto, non cancella niente", () => {
    const { store } = manualStore();
    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(IMU));

    store.dispatch(event(LINK_BINARY));

    expect(store.getSnapshot().imu).not.toBeNull();
  });

  it("tiene min e max dei canali dall'ultima connessione", () => {
    const { store } = manualStore();
    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(RC));
    store.dispatch(event({ ...RC, channels: [992, ...RC.channels.slice(1)] }));

    const range = store.getSnapshot().rcRange;
    expect(range?.min[0]).toBe(172);
    expect(range?.max[0]).toBe(992);
  });

  it("smette di avvisare chi si è disiscritto", () => {
    const { store, frame } = manualStore();
    const listener = vi.fn();
    const unsubscribe = store.subscribe(listener);

    unsubscribe();
    store.dispatch(event(IMU));
    frame();

    expect(listener).not.toHaveBeenCalled();
  });
  it("tiene lo stato della registrazione sul drone e lo scaricamento", () => {
    const { store } = manualStore();
    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(BLACKBOX_STATUS));
    store.dispatch(event(BLACKBOX_DOWNLOAD));

    const snapshot = store.getSnapshot();
    expect(snapshot.blackboxStatus?.samples).toBe(3510);
    expect(snapshot.blackboxDownload?.received).toBe(1250);
  });

  it("a drone staccato tiene solo lo scaricamento finito", () => {
    const { store } = manualStore();
    const closed = { ...LINK_BINARY, mode: "closed", firmware: null };
    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(BLACKBOX_STATUS));
    store.dispatch(event(BLACKBOX_DOWNLOAD));
    store.dispatch(event(closed));

    expect(store.getSnapshot().blackboxStatus).toBeNull();
    expect(store.getSnapshot().blackboxDownload).toBeNull();

    const done = { ...BLACKBOX_DOWNLOAD, received: 3510 };
    store.dispatch(event(LINK_BINARY));
    store.dispatch(event(done));
    store.dispatch(event(closed));

    expect(store.getSnapshot().blackboxDownload).toEqual(done);
  });
});
