/** Il valore più basso e più alto visto per ogni canale, in grezzi CRSF. */
export type ChannelRange = {
  min: readonly number[];
  max: readonly number[];
};

/**
 * Allarga min e max con un nuovo frame di canali. Lo 0 vuol dire "mai
 * ricevuto": non è una posizione dello stick e non conta.
 */
export function widenRange(
  range: ChannelRange | null,
  channels: readonly number[]
): ChannelRange {
  const min = channels.map((value, i) => {
    const previous = range?.min[i] ?? 0;
    if (value === 0) return previous;
    return previous === 0 ? value : Math.min(previous, value);
  });

  const max = channels.map((value, i) => {
    const previous = range?.max[i] ?? 0;
    return value === 0 ? previous : Math.max(previous, value);
  });

  return { min, max };
}
