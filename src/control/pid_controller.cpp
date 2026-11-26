#include "pid_controller.h"

#include <algorithm>

using namespace std;
using namespace fcp;

namespace {

// Metà di iterm_limit e pidsum_limit di Betaflight (400 e 500 su 1000): per
// le prove sulla sbarra un errore non diventa violento. Prima del volo vero
// si torna a 0.4 e 0.5.
constexpr float I_LIMIT = 0.2f;
constexpr float OUTPUT_LIMIT = 0.25f;

// Il gyro esce già filtrato a 184 Hz dall'MPU6500: questo è solo per il D.
constexpr float D_CUTOFF_HZ = 100.0f;

// Gas sotto il 5% (min_check di Betaflight): il drone è a terra.
constexpr float THROTTLE_LOW = 0.05f;

// I guadagni sono in millesimi di motore, il PID lavora in frazione.
PidGains toGains(const AxisTuningMsg &tuning) {
  return {tuning.p / 1000.0f, tuning.i / 1000.0f, tuning.d / 1000.0f};
}

} // namespace

PidController::PidController(const Sticks &sticks, const Imu &imu,
                             const Settings &settings, uint32_t periodUs)
    : sticks(sticks), imu(imu), settings(settings), minDtUs(periodUs / 2),
      maxDtUs(periodUs * 4), roll(I_LIMIT, OUTPUT_LIMIT, D_CUTOFF_HZ),
      pitch(I_LIMIT, OUTPUT_LIMIT, D_CUTOFF_HZ),
      yaw(I_LIMIT, OUTPUT_LIMIT, D_CUTOFF_HZ) {}

Vec3 PidController::update(bool armed, uint32_t nowUs) {
  uint32_t dtUs = nowUs - lastUs;
  lastUs = nowUs;

  // Gas al minimo come da disarmato: abbassarlo deve sempre calmare il drone,
  // e a terra un I carico al decollo lo ribalta.
  if (!armed || sticks.getThrottle() < THROTTLE_LOW) {
    roll.reset();
    pitch.reset();
    yaw.reset();
    setpoint = {0.0f, 0.0f, 0.0f};
    return {0.0f, 0.0f, 0.0f};
  }

  const TuningMsg &tuning = settings.getTuning();
  const Vec3 &gyro = imu.getGyro();

  // Dopo un blocco lungo (es. I2C) l'I non deve caricarsi tutto in un colpo.
  float dt = clamp(dtUs, minDtUs, maxDtUs) / 1e6f;

  setpoint = {sticks.getRoll() * tuning.roll.rate,
              sticks.getPitch() * tuning.pitch.rate,
              sticks.getYaw() * tuning.yaw.rate};

  return {updateAxis(roll, setpoint.x, gyro.x, dt, tuning.roll),
          updateAxis(pitch, setpoint.y, gyro.y, dt, tuning.pitch),
          updateAxis(yaw, setpoint.z, gyro.z, dt, tuning.yaw)};
}

float PidController::updateAxis(Pid &pid, float setpoint, float gyro, float dt,
                                const AxisTuningMsg &tuning) {
  return pid.update(setpoint, gyro, dt, toGains(tuning));
}
