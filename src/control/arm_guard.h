#pragma once
#include <cstdint>

#include "comms/logger.h"
#include "config/settings.h"
#include "radio/receiver.h"

// Decide quando i motori possono girare.
// Si arma solo se: c'è segnale, l'interruttore passa da giù a su e il gas è
// a zero. Si disarma con l'interruttore giù o senza segnale.
class ArmGuard {
public:
  ArmGuard(Logger &logger, const Receiver &receiver, const Settings &settings)
      : logger(logger), receiver(receiver), settings(settings) {}

  // A ogni giro di loop.
  void update();

  bool isArmed() const { return armed; }

private:
  static constexpr uint16_t ARM_SWITCH_ON = 1500; // sopra = interruttore su

  Logger &logger;
  const Receiver &receiver;
  const Settings &settings;

  bool armed = false;
  // Senza il passaggio da giù a su non si arma: né all'accensione con
  // l'interruttore già su, né dopo un rifiuto o una perdita di segnale.
  bool switchWasOff = false;
};
