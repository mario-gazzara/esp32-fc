#pragma once

#include "comms/fc_link.h"
#include "comms/logger.h"
#include "control/mixer.h"
#include "dshot.h"

// I 4 motori del drone, nell'ordine del mixer (M1-M4).
class Motors {
public:
  Motors(Logger &logger, Link &link);

  // Configura l'uscita di ogni motore, segnala quelli che non partono.
  void begin();

  // A 1 kHz: da armato manda i comandi del mixer, da disarmato ferma tutto.
  // L'ESC vuole frame di continuo, anche da disarmato.
  // Applica anche le richieste di cambio verso arrivate dall'interfaccia.
  void update(bool armed, const MotorCommands &commands);

  // Il gas mandato agli ESC all'ultimo update(), 0..1 di THROTTLE_MAX (con il
  // minimo da armato); 0 da disarmato.
  const MotorCommands &getOutputs() const { return outputs; }

private:
  // Cambia il verso chiesto e lo salva nell'ESC, solo da disarmato.
  void applyDirectionRequest(bool armed);

  Logger &logger;
  Link &link;
  Dshot motors[MOTOR_COUNT];
  MotorCommands outputs{};
};
