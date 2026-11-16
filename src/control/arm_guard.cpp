#include "arm_guard.h"

void ArmGuard::update(bool switchOn, uint16_t throttle, bool hasSignal) {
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

  if (throttle > 0) {
    logger.logWarning("Armamento rifiutato: abbassa il gas e riprova");
    return;
  }

  armed = true;
  logger.logInfo("Armato");
}
