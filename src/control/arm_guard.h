#pragma once
#include <cstdint>

#include "comms/logger.h"

// Decide quando i motori possono girare.
// Si arma solo se: c'è segnale, l'interruttore passa da giù a su e il gas è
// a zero. Si disarma con l'interruttore giù o senza segnale.
class ArmGuard {
public:
  explicit ArmGuard(Logger &logger) : logger(logger) {}

  // A ogni giro di loop.
  void update(bool switchOn, uint16_t throttle, bool hasSignal);

  bool isArmed() const { return armed; }

private:
  Logger &logger;
  bool armed = false;
  // Senza il passaggio da giù a su non si arma: né all'accensione con
  // l'interruttore già su, né dopo un rifiuto o una perdita di segnale.
  bool switchWasOff = false;
};
