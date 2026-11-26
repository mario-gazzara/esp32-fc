#pragma once
#include <cstdint>

#include "config/settings.h"
#include "mpu6500_math.h"
#include "pid.h"
#include "radio/sticks.h"
#include "sensors/imu.h"

// Anello di velocità (modalità acro): gli stick chiedono una velocità di
// rotazione, il giroscopio misura quella vera e un PID per asse ne fa la
// correzione per il mixer. Guadagni e rate da Settings.
class PidController {
public:
  // periodUs: ogni quanto si chiama update(), per limitare dt.
  PidController(const Sticks &sticks, const Imu &imu, const Settings &settings,
                uint32_t periodUs);

  // Dopo imu.update(). Correzioni di rollio, beccheggio e imbardata (x, y, z
  // come gli assi FRD) per il mixer; da disarmato o con il gas sotto il 5%
  // zero. Il dt è il tempo vero dall'update() prima, che può arrivare in
  // ritardo.
  Vec3 update(bool armed, uint32_t nowUs);

  // Per la registrazione: velocità chieste (°/s) e termini dell'ultimo giro.
  const Vec3 &getSetpoint() const { return setpoint; }
  PidTerms getRollTerms() const { return roll.getTerms(); }
  PidTerms getPitchTerms() const { return pitch.getTerms(); }
  PidTerms getYawTerms() const { return yaw.getTerms(); }

private:
  float updateAxis(Pid &pid, float setpoint, float gyro, float dt,
                   const fcp::AxisTuningMsg &tuning);

  const Sticks &sticks;
  const Imu &imu;
  const Settings &settings;
  uint32_t minDtUs;
  uint32_t maxDtUs;
  uint32_t lastUs = 0;
  Vec3 setpoint{0.0f, 0.0f, 0.0f};

  Pid roll;
  Pid pitch;
  Pid yaw;
};
