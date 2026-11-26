import { DEFAULT_CHANNEL_MAP } from "@/lib/drone/channel-map";
import { type ChannelRange, widenRange } from "@/lib/drone/channel-range";
import type {
  BatteryEvent,
  BlackboxDownloadEvent,
  BlackboxStatusEvent,
  ChannelMap,
  DroneEvent,
  ImuEvent,
  LinkState,
  LogEvent,
  RcEvent,
  StatusEvent,
  Tuning,
} from "@/lib/drone/events";
import type { Streams } from "@/lib/drone/streams";

/** Il WebSocket verso il backend: aperto vuol dire che il backend risponde. */
export type SocketState = "connecting" | "open" | "closed";

export type LogEntry = LogEvent & { id: number; receivedAt: number };

export type DroneSnapshot = {
  socket: SocketState;
  link: LinkState;
  imu: ImuEvent | null;
  rc: RcEvent | null;
  /** Quando è arrivato l'ultimo evento rc (Date.now()), per "N ms fa". */
  rcReceivedAt: number | null;
  /** Min e max di ogni canale dall'ultima connessione. */
  rcRange: ChannelRange | null;
  status: StatusEvent | null;
  battery: BatteryEvent | null;
  /** Come è montata l'IMU (0-7): null finché il drone non lo dice. */
  alignment: number | null;
  /** Zona morta degli stick (0-100, unità CRSF): null finché il drone non lo dice. */
  deadband: number | null;
  yawDeadband: number | null;
  /** Su quale canale arriva ogni comando: null finché il drone non lo dice. */
  channelMap: ChannelMap | null;
  /** P e rate di ogni asse: null finché il drone non li dice. */
  tuning: Tuning | null;
  /** La registrazione nella RAM del drone: null finché non la dice. */
  blackboxStatus: BlackboxStatusEvent | null;
  /** Lo scaricamento nel backend; quello finito resta anche a drone staccato. */
  blackboxDownload: BlackboxDownloadEvent | null;
  /** Le frequenze scelte nel backend: null finché non le abbiamo lette. */
  streams: Streams | null;
  logs: readonly LogEntry[];
};

/** Le impostazioni salvate nel drone, come stanno nello snapshot. */
export type DroneConfig = Pick<
  DroneSnapshot,
  "alignment" | "deadband" | "yawDeadband" | "channelMap" | "tuning"
>;

/** La mappa dei canali, o quella di default finché il drone non la dice. */
export function channelMapOf(snapshot: DroneSnapshot): ChannelMap {
  return snapshot.channelMap ?? DEFAULT_CHANNEL_MAP;
}

type Schedule = (flush: () => void) => void;

const CLOSED_LINK: LinkState = {
  type: "link",
  mode: "closed",
  port: null,
  firmware: null,
  error: null,
};

// Quello che vale solo per la connessione in corso: si butta quando cambia.
const NO_TELEMETRY = {
  imu: null,
  rc: null,
  rcReceivedAt: null,
  rcRange: null,
  status: null,
  battery: null,
  alignment: null,
  deadband: null,
  yawDeadband: null,
  channelMap: null,
  tuning: null,
  blackboxStatus: null,
} satisfies Partial<DroneSnapshot>;

export const INITIAL_SNAPSHOT: DroneSnapshot = {
  socket: "connecting",
  link: CLOSED_LINK,
  ...NO_TELEMETRY,
  blackboxDownload: null,
  streams: null,
  logs: [],
};

const MAX_LOGS = 500;

/**
 * Tutto quello che arriva dal drone, fuori da React.
 *
 * Gli eventi arrivano anche 1000 volte al secondo: lo store li applica subito,
 * ma avvisa i componenti al massimo una volta per fotogramma. Chi ha bisogno
 * di ogni singolo campione (il filtro dell'assetto, l'assetto comandato dagli
 * stick) usa `onImu` e `onRc`.
 */
export class DroneStore {
  private snapshot: DroneSnapshot = INITIAL_SNAPSHOT;
  private readonly listeners = new Set<() => void>();
  private readonly imuListeners = new Set<(imu: ImuEvent) => void>();
  private readonly rcListeners = new Set<(rc: RcEvent) => void>();
  private notifyPending = false;
  private nextLogId = 1;

  constructor(
    private readonly schedule: Schedule = scheduleFrame,
    private readonly maxLogs = MAX_LOGS
  ) {}

  /** Per useSyncExternalStore: stesso oggetto finché non cambia qualcosa. */
  getSnapshot = (): DroneSnapshot => this.snapshot;

  subscribe = (listener: () => void): (() => void) => {
    this.listeners.add(listener);
    return () => this.listeners.delete(listener);
  };

  /** Ogni campione IMU, appena arriva, senza aspettare il fotogramma. */
  onImu(listener: (imu: ImuEvent) => void): () => void {
    this.imuListeners.add(listener);
    return () => this.imuListeners.delete(listener);
  }

  /** Ogni pacchetto dei canali radio, appena arriva. */
  onRc(listener: (rc: RcEvent) => void): () => void {
    this.rcListeners.add(listener);
    return () => this.rcListeners.delete(listener);
  }

  dispatch(event: DroneEvent): void {
    switch (event.type) {
      case "link":
        // Connesso, disconnesso o passato a testo: i valori di prima non
        // valgono più (e min/max dei canali ripartono da capo).
        this.update(
          event.mode === this.snapshot.link.mode
            ? { link: event }
            : {
                link: event,
                ...NO_TELEMETRY,
                blackboxDownload: finishedDownload(this.snapshot),
              }
        );
        break;

      case "imu":
        this.imuListeners.forEach((listener) => listener(event));
        this.update({ imu: event });
        break;

      case "rc":
        this.rcListeners.forEach((listener) => listener(event));
        this.update({
          rc: event,
          rcReceivedAt: Date.now(),
          rcRange: widenRange(this.snapshot.rcRange, event.channels),
        });
        break;

      case "status":
        this.update({ status: event });
        break;

      case "battery":
        this.update({ battery: event });
        break;

      case "log":
        this.appendLog(event);
        break;

      case "blackbox_status":
        this.update({ blackboxStatus: event });
        break;

      case "blackbox_download":
        this.update({ blackboxDownload: event });
        break;

      case "config":
        this.applyConfig({
          alignment: event.alignment,
          deadband: event.deadband,
          yawDeadband: event.yaw_deadband,
          channelMap: event.channel_map,
          tuning: event.tuning,
        });
        break;
    }
  }

  setSocket(socket: SocketState): void {
    if (socket === "open") {
      this.update({ socket });
      return;
    }

    // Senza backend non sappiamo com'è messo il drone: lo diamo per chiuso.
    this.update({
      socket,
      link: CLOSED_LINK,
      ...NO_TELEMETRY,
      blackboxDownload: null,
      streams: null,
    });
  }

  /** Anche solo una parte: dopo un salvataggio, senza aspettare il drone. */
  applyConfig(config: Partial<DroneConfig>): void {
    this.update(config);
  }

  setStreams(streams: Streams | null): void {
    this.update({ streams });
  }

  clearLogs(): void {
    this.update({ logs: [] });
  }

  private appendLog(event: LogEvent): void {
    const entry = { ...event, id: this.nextLogId++, receivedAt: Date.now() };
    const logs = [...this.snapshot.logs, entry].slice(-this.maxLogs);
    this.update({ logs });
  }

  private update(changes: Partial<DroneSnapshot>): void {
    this.snapshot = { ...this.snapshot, ...changes };

    if (this.notifyPending) {
      return;
    }

    this.notifyPending = true;
    this.schedule(() => {
      this.notifyPending = false;
      this.listeners.forEach((listener) => listener());
    });
  }
}

// Il backend butta lo scaricamento a metà quando il drone si stacca; quello
// finito lo tiene.
function finishedDownload(
  snapshot: DroneSnapshot
): BlackboxDownloadEvent | null {
  const download = snapshot.blackboxDownload;
  return download !== null && download.received === download.total
    ? download
    : null;
}

/** Uno per tutta la pagina: c'è un solo drone. */
export const droneStore = new DroneStore();

function scheduleFrame(flush: () => void): void {
  if (typeof requestAnimationFrame === "function") {
    requestAnimationFrame(flush);
  } else {
    setTimeout(flush, 16);
  }
}
