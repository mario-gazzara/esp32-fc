#include "motors.h"

#include "pins.h"

using namespace fcp;

static_assert(MOTORS == MOTOR_COUNT, "protocollo e mixer: stessi motori");

namespace {

// ESC in DShot300 (DShot600 dava scatti con i fili della breadboard).
constexpr DshotSpeed MOTOR_SPEED = DshotSpeed::DShot300;

} // namespace

Motors::Motors(Logger &logger, Link &link)
    : logger(logger), link(link), motors{Dshot(MOTOR_PINS[0], MOTOR_SPEED),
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
  applyDirectionRequest(armed);

  if (!armed) {
    for (Dshot &motor : motors)
      motor.stop();

    outputs.fill(0.0f);
    return;
  }

  for (size_t m = 0; m < MOTOR_COUNT; m++) {
    uint16_t sent = motors[m].setNormalizedThrottle(commands[m]);
    outputs[m] = float(sent) / Motor::THROTTLE_MAX;
  }
}

void Motors::applyDirectionRequest(bool armed) {
  MotorDirectionMsg request;

  if (!link.takeMotorDirectionRequest(request))
    return;

  unsigned number = request.motor + 1;

  if (armed) {
    logger.logWarning("Motore %u: verso non cambiato, prima disarma", number);
    return;
  }

  // Blocca il loop per ~20 ms: va bene solo perché è disarmato.
  Dshot &motor = motors[request.motor];
  motor.setDirection(request.reversed != 0);
  motor.saveSettings();

  logger.logInfo("Motore %u: verso %s, salvato nell'ESC", number,
                 request.reversed ? "invertito" : "normale");
}
