// Il meno tipografico: largo come il più, così le colonne di numeri non ballano.
const MINUS = "−";

/** Con il segno sempre davanti: +0.09, −7.6, 0.0. */
export function formatSigned(value: number, digits: number): string {
  const text = Math.abs(value).toFixed(digits);

  // -0.001 arrotondato è "0.00": niente segno davanti a uno zero.
  if (Number(text) === 0) {
    return text;
  }

  return `${value < 0 ? MINUS : "+"}${text}`;
}

/** Millisecondi dall'accensione → hh:mm:ss. */
export function formatUptime(ms: number): string {
  const seconds = Math.floor(ms / 1000);
  const minutes = Math.floor(seconds / 60);
  const hours = Math.floor(minutes / 60);
  const pad = (n: number) => String(n).padStart(2, "0");

  return `${pad(hours)}:${pad(minutes % 60)}:${pad(seconds % 60)}`;
}
