export type Spin = "orario" | "antiorario";

export type MotorInfo = {
  /** 0-3, come lo vuole il drone. */
  index: number;
  label: string;
  position: string;
  /** Verso che si aspetta il mixer, visto dall'alto. */
  spin: Spin;
};

/** Quad X "props in", come il mixer del firmware e il default di Betaflight. */
export const MOTORS: readonly MotorInfo[] = [
  { index: 0, label: "M1", position: "Dietro destra", spin: "orario" },
  { index: 1, label: "M2", position: "Davanti destra", spin: "antiorario" },
  { index: 2, label: "M3", position: "Dietro sinistra", spin: "antiorario" },
  { index: 3, label: "M4", position: "Davanti sinistra", spin: "orario" },
];

/** In ordine di lettura sul drone visto dall'alto, muso in su. */
export const MOTORS_FROM_ABOVE: readonly MotorInfo[] = [3, 1, 2, 0].map(
  (index) => MOTORS[index]
);
