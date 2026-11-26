#pragma once
#include <cstdint>

#include "comms/logger.h"
#include "config/settings.h"
#include "radio/receiver.h"
#include "sensors/imu.h"

// Decide quando i motori possono girare.
// Si arma solo se: c'è segnale, l'interruttore passa da giù a su, il gas è
// a zero e il gyro legge. Si disarma con l'interruttore giù, senza segnale o
// se il gyro smette di leggere.
class ArmGuard {
public:
  ArmGuard(Logger &logger, const Receiver &receiver, const Settings &settings,
           const Imu &imu)
      : logger(logger), receiver(receiver), settings(settings), imu(imu) {}

  // A ogni giro di loop.
  void update();

  bool isArmed() const { return armed; }

private:
  static constexpr uint16_t ARM_SWITCH_ON = 1500; // sopra = interruttore su

  Logger &logger;
  const Receiver &receiver;
  const Settings &settings;
  const Imu &imu;

  bool armed = false;
  // Senza il passaggio da giù a su non si arma: né all'accensione con
  // l'interruttore già su, né dopo un rifiuto o una perdita di segnale.
  bool switchWasOff = false;
};
