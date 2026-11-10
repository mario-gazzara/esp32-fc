/**
 * La batteria vista dal configuratore: volt totali, volt per cella e quanto
 * preoccuparsi.
 *
 * Una LiPo è fatta di celle in serie: 4,2 V l'una da carica, circa 3,7 V a
 * metà, sotto i 3,5 V è ora di atterrare. Ragionare per cella vale per
 * qualsiasi batteria: 25,2 V in una 6S sono 4,2 V per cella.
 */

export type BatteryLevel = "ok" | "warn" | "danger";

export type BatteryReading = {
  volts: number;
  cellVolts: number;
  level: BatteryLevel;
  /** Dove sta la cella tra vuota (0) e carica (1), per la barra. */
  fraction: number;
};

/**
 * Il drone vola con una 6S. Il numero di celle non si può ricavare dalla
 * tensione in modo sicuro: una 6S scarica (20 V) sembra una 5S carica.
 */
export const CELLS = 6;

const CELL_FULL_V = 4.2;
const CELL_EMPTY_V = 3.3;
const CELL_WARN_V = 3.7;
const CELL_DANGER_V = 3.5;

// Sotto questa tensione non c'è una batteria. Con il pin a 0 V l'ADC
// dell'ESP32 non segna 0 ma circa 100-150 mV (vicino allo zero non è
// lineare): moltiplicati per 11 fanno 1-2 V che non esistono.
const NO_BATTERY_V = 3;

/** null se la batteria non è collegata. */
export function batteryReading(voltageMv: number): BatteryReading | null {
  const volts = voltageMv / 1000;

  if (volts < NO_BATTERY_V) {
    return null;
  }

  const cellVolts = volts / CELLS;
  const fraction = Math.min(
    1,
    Math.max(0, (cellVolts - CELL_EMPTY_V) / (CELL_FULL_V - CELL_EMPTY_V))
  );

  return { volts, cellVolts, level: cellLevel(cellVolts), fraction };
}

function cellLevel(cellVolts: number): BatteryLevel {
  if (cellVolts < CELL_DANGER_V) return "danger";
  if (cellVolts < CELL_WARN_V) return "warn";
  return "ok";
}
