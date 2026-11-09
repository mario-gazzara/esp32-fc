import type { Vector3 } from "@/lib/drone/events";

/**
 * Gli ultimi secondi di campioni a tre assi, in un buffer circolare a
 * dimensione fissa: a 1 kHz arrivano mille campioni al secondo e non vogliamo
 * creare un oggetto per ognuno.
 *
 * Il tempo è quello del drone (micros(), intero a 32 bit che riparte da zero):
 * le età si calcolano "modulo 2^32", come nel filtro dell'assetto.
 */
export class SampleWindow {
  private readonly time: Uint32Array;
  private readonly values: Float32Array;
  private start = 0;
  private count = 0;

  constructor(
    private readonly windowUs: number,
    private readonly capacity: number
  ) {
    this.time = new Uint32Array(capacity);
    this.values = new Float32Array(capacity * 3);
  }

  get size(): number {
    return this.count;
  }

  push(timeUs: number, { x, y, z }: Vector3): void {
    const at = (this.start + this.count) % this.capacity;
    this.time[at] = timeUs >>> 0;
    this.values[at * 3] = x;
    this.values[at * 3 + 1] = y;
    this.values[at * 3 + 2] = z;

    if (this.count < this.capacity) {
      this.count++;
    } else {
      this.start = (this.start + 1) % this.capacity;
    }

    this.prune(timeUs >>> 0);
  }

  clear(): void {
    this.start = 0;
    this.count = 0;
  }

  /**
   * Ogni campione dal più vecchio al più recente, con l'età in µs rispetto
   * all'ultimo.
   */
  forEach(visit: (ageUs: number, x: number, y: number, z: number) => void) {
    if (this.count === 0) return;

    const latest = this.time[(this.start + this.count - 1) % this.capacity];

    for (let i = 0; i < this.count; i++) {
      const at = (this.start + i) % this.capacity;
      visit(
        (latest - this.time[at]) >>> 0,
        this.values[at * 3],
        this.values[at * 3 + 1],
        this.values[at * 3 + 2]
      );
    }
  }

  /** Il valore assoluto più grande, su tutti gli assi. */
  peak(): number {
    let peak = 0;

    for (let i = 0; i < this.count; i++) {
      const at = (this.start + i) % this.capacity;
      for (let axis = 0; axis < 3; axis++) {
        peak = Math.max(peak, Math.abs(this.values[at * 3 + axis]));
      }
    }

    return peak;
  }

  private prune(latest: number): void {
    // Più vecchi della finestra, o "nel futuro" (il drone si è riavviato e il
    // tempo è ripartito): fuori.
    while (this.count > 1) {
      const age = (latest - this.time[this.start]) >>> 0;
      if (age <= this.windowUs) break;
      this.start = (this.start + 1) % this.capacity;
      this.count--;
    }
  }
}
