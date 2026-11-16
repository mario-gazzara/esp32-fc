#include "arm_guard.h"

#include "utils/utils.h"

void ArmGuard::update(uint16_t armChannel, uint16_t throttleChannel,
                      bool hasSignal) {
  bool switchOn = armChannel > ARM_SWITCH_ON;
  bool throttleLow = throttleChannel <= RC_MIN + THROTTLE_DEADBAND;

  if (armed) {
    if (!hasSignal) {
      armed = false;
      logger.logWarning("Disarmato: segnale radio perso");
    } else if (!switchOn) {
      armed = false;
      logger.logInfo("Disarmato");
    }
    return;
  }

  if (!hasSignal)
    return;

  if (!switchOn) {
    switchWasOff = true;
    return;
  }

  if (!switchWasOff)
    return;

  switchWasOff = false;

  if (!throttleLow) {
    logger.logWarning("Armamento rifiutato: abbassa il gas e riprova");
    return;
  }

  armed = true;
  logger.logInfo("Armato");
}
