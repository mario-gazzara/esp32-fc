import type { LinkState, RcEvent } from "@/lib/drone/events";
import type { Streams } from "@/lib/drone/streams";

/** Perché un pannello non ha dati, detto a chi guarda. */
export type Notice = {
  title: string;
  text: string;
  /** I dati dovrebbero arrivare da un momento all'altro: si mostra la rotella. */
  waiting: boolean;
};

// Disconnesso o backend spento non sono qui: lì ci pensa l'invito a
// collegarsi, che copre tutta la pagina.

export function imuNotice(
  mode: LinkState["mode"],
  streams: Streams | null,
  hasImu: boolean
): Notice | null {
  if (mode === "closed") return null;

  if (mode === "text") {
    return {
      title: "Modalità testo",
      text: "Il firmware stampa solo testo. Assetto e grafici si attivano in modalità binaria.",
      waiting: false,
    };
  }

  if (streams?.imu_hz === 0) {
    return {
      title: "Invio IMU spento",
      text: "Scegli una frequenza IMU nel pannello Frequenze della Dashboard.",
      waiting: false,
    };
  }

  if (!hasImu) {
    return {
      title: "In attesa dei dati IMU",
      text: "Collegato, ma dal drone non è ancora arrivato nessun pacchetto IMU.",
      waiting: true,
    };
  }

  return null;
}

export function radioNotice(
  mode: LinkState["mode"],
  streams: Streams | null,
  rc: RcEvent | null
): Notice | null {
  if (mode === "closed") return null;

  if (mode === "text") {
    return {
      title: "Modalità testo",
      text: "I canali radio si vedono in modalità binaria.",
      waiting: false,
    };
  }

  if (streams?.rc_hz === 0) {
    return {
      title: "Invio canali spento",
      text: "Scegli una frequenza per i canali radio nel pannello Frequenze.",
      waiting: false,
    };
  }

  if (rc === null) {
    return {
      title: "In attesa dei canali",
      text: "Collegato, ma dal drone non sono ancora arrivati i canali radio.",
      waiting: true,
    };
  }

  if (rc.frames_per_second === 0) {
    return {
      title: "Ricevente non collegata",
      text: "Nessun frame CRSF dalla ricevente.",
      waiting: false,
    };
  }

  return null;
}
