#pragma once
#include <cstdint>

class Mixer {
public:
  // Zona morta attorno al centro, in valori CRSF.
  // (deadband, yaw_deadband): di default 0, si alza solo se lo stick a riposo
  // non torna esattamente a 992.
  void setDeadband(uint8_t value) { deadband = value; }
  void setYawDeadband(uint8_t value) { yawDeadband = value; }

  // Canale del gas → 0.0 (giù) .. 1.0 (su).
  static float normalizeThrottle(uint16_t channel);

  // Roll e pitch → -1.0 .. +1.0, 0.0 al centro.
  float normalizeStick(uint16_t channel) const;

  // Yaw → -1.0 .. +1.0, con la sua zona morta.
  float normalizeYaw(uint16_t channel) const;

private:
  static float normalizeAxis(uint16_t channel, uint8_t deadband);

  uint8_t deadband = 0;
  uint8_t yawDeadband = 0;
};
