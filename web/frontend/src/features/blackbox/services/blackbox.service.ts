import { apiRequest } from "@/lib/api/client";

import { blackboxSchema } from "../schemas/recording";

/** La registrazione in volo che il backend ha scaricato dal drone. */
export const blackboxService = {
  get: () => apiRequest("/blackbox", blackboxSchema),
};
