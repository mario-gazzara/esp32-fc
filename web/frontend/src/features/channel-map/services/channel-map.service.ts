import { apiRequest } from "@/lib/api/client";
import { type ChannelMap, channelMapSchema } from "@/lib/drone/events";

/**
 * Salva la mappa dei canali nel drone. 409 se il drone non è collegato in
 * binario, 422 se un canale è fuori da 0-15 o usato due volte: arrivano come
 * ApiError con il messaggio del backend.
 */
export const channelMapService = {
  set: (map: ChannelMap) =>
    apiRequest("/link/channel-map", channelMapSchema, {
      method: "PUT",
      body: map,
    }),
};
