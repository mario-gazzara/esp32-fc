import { SampleWindow } from "./sample-window";

const V = (x: number) => ({ x, y: -x, z: 0 });

function ages(window: SampleWindow): number[] {
  const out: number[] = [];
  window.forEach((age) => out.push(age));
  return out;
}

describe("SampleWindow", () => {
  it("tiene solo i campioni dentro la finestra", () => {
    const window = new SampleWindow(1000, 100);

    for (let t = 0; t <= 3000; t += 500) {
      window.push(t, V(t));
    }

    expect(ages(window)).toEqual([1000, 500, 0]);
  });

  it("pieno, butta i più vecchi", () => {
    const window = new SampleWindow(1_000_000, 3);

    for (let t = 0; t < 5; t++) {
      window.push(t, V(t));
    }

    expect(window.size).toBe(3);
    expect(ages(window)).toEqual([2, 1, 0]);
  });

  it("micros() che riparte da zero non svuota la finestra", () => {
    const window = new SampleWindow(1000, 100);
    window.push(0xffff_ff00, V(1));
    window.push(0x0000_0100, V(2));

    expect(ages(window)).toEqual([512, 0]);
  });

  it("un drone riavviato (tempo che torna indietro) ricomincia da capo", () => {
    const window = new SampleWindow(1000, 100);
    window.push(5_000_000, V(1));
    window.push(100, V(2));

    expect(ages(window)).toEqual([0]);
  });

  it("peak è il valore assoluto più grande su tutti gli assi", () => {
    const window = new SampleWindow(1000, 100);
    window.push(0, { x: 1, y: -30, z: 2 });
    window.push(1, { x: 12, y: 0, z: 0 });

    expect(window.peak()).toBe(30);
  });
});
