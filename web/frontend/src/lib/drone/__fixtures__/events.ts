// Messaggi come li manda il backend (stessi valori dei suoi test in
// web/backend/tests/core/test_api.py).
export const LINK_BINARY = {
  type: "link",
  mode: "binary",
  port: "/dev/cu.usbserial-0001",
  firmware: { protocol_version: 1, name: "esp32-fc" },
  error: null,
};

export const IMU = {
  type: "imu",
  time_us: 42,
  accel: { x: 0, y: -0.5, z: 1 },
  gyro: { x: 10, y: -2.5, z: 0.25 },
};

export const RC = {
  type: "rc",
  time_us: 1000000,
  channels: [
    172, 992, 1811, 992, 172, 1811, 992, 992, 0, 1, 2, 3, 1000, 2000, 2047, 500,
  ],
  frames_per_second: 150,
};

export const STATUS = {
  type: "status",
  imu_reads: 1000,
  imu_errors: 3,
  loop_max_us: 420,
  uptime_ms: 61000,
};

export const BATTERY = {
  type: "battery",
  voltage_mv: 24350,
  pin_mv: 2213,
};

export const LOG_FRAME = {
  type: "log",
  level: "warning",
  text: "gyro 0.5 °/s",
  source: "frame",
};

export const CONFIG = {
  type: "config",
  alignment: 3,
  deadband: 5,
  yaw_deadband: 8,
  channel_map: { roll: 1, pitch: 2, throttle: 0, yaw: 3, arm: 6, record: 7 },
  tuning: {
    roll: { p: 1.44, i: 19.6, d: 0.0159, rate: 670 },
    pitch: { p: 1.51, i: 20.5, d: 0.018, rate: 600 },
    yaw: { p: 1.44, i: 19.6, d: 0, rate: 400 },
  },
};

export const BLACKBOX_STATUS = {
  type: "blackbox_status",
  id: 4521,
  samples: 3510,
  capacity: 3650,
  rate_hz: 1000,
  recording: false,
};

export const BLACKBOX_DOWNLOAD = {
  type: "blackbox_download",
  id: 4521,
  received: 1250,
  total: 3510,
};
