import { z } from "zod";

import { apiRequest } from "@/lib/api/client";

/**
 * Chiede al drone di rifare lo zero del gyro. 409 se il drone non è collegato
 * in binario. L'esito arriva come log del drone.
 */
export const gyroService = {
  calibrate: () =>
    apiRequest("/link/gyro/calibration", z.null(), { method: "POST" }),
};
