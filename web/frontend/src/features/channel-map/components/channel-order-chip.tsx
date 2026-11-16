"use client";

import { Chip } from "@/components/ui/chip";
import { useChannelMap } from "@/hooks/use-channel-map";

import { stickOrder } from "../lib/channel-map";

/** L'ordine degli stick e il canale di armamento, come li vede il drone. */
export function ChannelOrderChips() {
  const map = useChannelMap();
  const order = stickOrder(map);

  return (
    <>
      <Chip>{order === null ? "mappa personalizzata" : `ordine ${order}`}</Chip>
      <Chip>armamento CH{map.arm + 1}</Chip>
    </>
  );
}
