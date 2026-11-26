#include "arm_guard.h"

#include "utils/utils.h"

using namespace fcp;

void ArmGuard::update() {
  const ChannelMapMsg &channelMap = settings.getChannelMap();
  bool hasSignal = receiver.hasSignal();
  bool switchOn = receiver.getChannel(channelMap.arm) > ARM_SWITCH_ON;
  bool throttleLow =
      receiver.getChannel(channelMap.throttle) <= RC_MIN + THROTTLE_DEADBAND;

  if (armed) {
    if (!hasSignal) {
      armed = false;
      logger.logWarning("Disarmato: segnale radio perso");
    } else if (!switchOn) {
      armed = false;
      logger.logInfo("Disarmato");
    } else if (!imu.isWorking()) {
      // Senza gyro il PID spingerebbe alla cieca.
      armed = false;
      logger.logError("Disarmato: il gyro non legge");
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

  if (imu.isCalibrating()) {
    logger.logWarning("Armamento rifiutato: calibrazione del gyro in corso");
    return;
  }

  if (!imu.isWorking()) {
    logger.logWarning("Armamento rifiutato: il gyro non legge");
    return;
  }

  armed = true;
  logger.logInfo("Armato");
}
