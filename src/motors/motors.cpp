#include "motors.h"

#include "pins.h"

namespace {

// ESC in DShot300 (DShot600 dava scatti con i fili della breadboard).
constexpr DshotSpeed MOTOR_SPEED = DshotSpeed::DShot300;

} // namespace

Motors::Motors(Logger &logger)
    : logger(logger), motors{Dshot(MOTOR_PINS[0], MOTOR_SPEED),
                             Dshot(MOTOR_PINS[1], MOTOR_SPEED),
                             Dshot(MOTOR_PINS[2], MOTOR_SPEED),
                             Dshot(MOTOR_PINS[3], MOTOR_SPEED)} {}

void Motors::begin() {
  for (size_t m = 0; m < MOTOR_COUNT; m++) {
    if (!motors[m].begin())
      logger.logError("Motore %u: RMT non avviato", unsigned(m + 1));
  }
}

void Motors::update(bool armed, const MotorCommands &commands) {
  if (!armed) {
    for (Dshot &motor : motors)
      motor.stop();

    return;
  }

  for (size_t m = 0; m < MOTOR_COUNT; m++)
    motors[m].setNormalizedThrottle(commands[m]);
}
