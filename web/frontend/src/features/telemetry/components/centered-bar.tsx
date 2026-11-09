type Props = {
  value: number | null;
  /** Il valore che riempie mezza barra. */
  scale: number;
};

/** Una barra con lo zero al centro: a destra i positivi, a sinistra i negativi. */
export function CenteredBar({ value, scale }: Props) {
  const half = value === null ? 0 : Math.min(Math.abs(value) / scale, 1) * 50;
  const left = value !== null && value < 0 ? 50 - half : 50;

  return (
    <div className="bg-track relative h-1.5 rounded-[3px]">
      <span className="bg-tick absolute -top-0.5 left-1/2 h-2.5 w-px" />
      {value !== null && (
        <div
          className="bg-data absolute inset-y-0 rounded-[3px]"
          style={{ left: `${left}%`, width: `${Math.max(half, 1)}%` }}
        />
      )}
    </div>
  );
}
