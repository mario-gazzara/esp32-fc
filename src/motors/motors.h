#pragma once

#include "comms/logger.h"
#include "control/mixer.h"
#include "dshot.h"

// I 4 motori del drone, nell'ordine del mixer (M1-M4).
class Motors {
public:
  explicit Motors(Logger &logger);

  // Configura l'uscita di ogni motore, segnala quelli che non partono.
  void begin();

  // A 1 kHz: da armato manda i comandi del mixer, da disarmato ferma tutto.
  // L'ESC vuole frame di continuo, anche da disarmato.
  void update(bool armed, const MotorCommands &commands);

private:
  Logger &logger;
  Dshot motors[MOTOR_COUNT];
};
