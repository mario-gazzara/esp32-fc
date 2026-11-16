#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

constexpr size_t MOTOR_COUNT = 4;

// Un valore per motore, nell'ordine M1-M4.
using MotorCommands = std::array<float, MOTOR_COUNT>;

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

  // Gas 0..1; roll, pitch e yaw -1..1, positivi = destra giù, muso su, muso
  // a destra (assi FRD). Ogni motore esce in 0..1.
  static MotorCommands mix(float throttle, float roll, float pitch, float yaw);

private:
  static float normalizeAxis(uint16_t channel, uint8_t deadband);

  // Riporta i comandi in 0..1 senza cambiare le differenze tra i motori, o
  // riducendole in proporzione se superano 1.
  static MotorCommands saturate(MotorCommands motors);

  uint8_t deadband = 0;
  uint8_t yawDeadband = 0;
};
