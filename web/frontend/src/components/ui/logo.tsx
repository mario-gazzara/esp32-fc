import { cn } from "@/lib/utils";

type Props = {
  size?: number;
  /** Tutto grigio: per gli stati vuoti, quando non c'è niente di vivo. */
  muted?: boolean;
  className?: string;
};

// La libellula: quattro ali azzurre come i dati, testa e corpo ambra come il
// muso del drone. Più piccola è, più spesso il tratto, per restare leggibile.
const WINGS = [
  "M16 11.4C12.6 7.4 7.6 6 2.8 7.6c3 3.9 8.6 5.4 13.2 3.8z",
  "M16 11.4C19.4 7.4 24.4 6 29.2 7.6c-3 3.9-8.6 5.4-13.2 3.8z",
  "M16 15.2C13 12.8 8.8 12.6 5.6 14.4c3 3 7.4 3.6 10.4.8z",
  "M16 15.2C19 12.8 23.2 12.6 26.4 14.4c-3 3-7.4 3.6-10.4.8z",
];

function Logo({ size = 28, muted = false, className }: Props) {
  const wing = muted ? "#5B6778" : "var(--data)";
  const body = muted ? "#5B6778" : "var(--amber)";

  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 32 32"
      fill="none"
      strokeWidth={size >= 48 ? 1.5 : size <= 16 ? 2.4 : 2}
      strokeLinecap="round"
      strokeLinejoin="round"
      role="img"
      aria-label="Logo AlphaFlight: una libellula"
      className={cn("flex-none", className)}
    >
      {WINGS.map((d) => (
        <path key={d} d={d} stroke={wing} />
      ))}
      <circle cx="16" cy="5.4" r="2.3" stroke={body} />
      <path d="M16 8.1V28.2" stroke={body} />
    </svg>
  );
}

export { Logo };
