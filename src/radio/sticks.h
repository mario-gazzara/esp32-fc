#pragma once
#include <cstdint>

#include "config/settings.h"
#include "radio/receiver.h"

// Gas e stick della radio, normalizzati: i canali e la zona morta arrivano
// da Settings.
class Sticks {
public:
  Sticks(const Receiver &receiver, const Settings &settings)
      : receiver(receiver), settings(settings) {}

  float getThrottle() const; // 0..1
  float getRoll() const;     // -1..1, positivo = destra giù
  float getPitch() const;    // -1..1, positivo = muso su (stick indietro)
  float getYaw() const;      // -1..1, positivo = muso a destra

private:
  // Da valore CRSF a -1..1: 0 al centro e dentro la zona morta.
  static float normalizeAxis(uint16_t channel, uint8_t deadband);

  const Receiver &receiver;
  const Settings &settings;
};
