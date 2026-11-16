#pragma once
#include <array>
#include <cstddef>

constexpr size_t MOTOR_COUNT = 4;

// Un valore per motore, nell'ordine M1-M4.
using MotorCommands = std::array<float, MOTOR_COUNT>;

class Mixer {
public:
  // Gas 0..1; roll, pitch e yaw -1..1, positivi = destra giù, muso su, muso
  // a destra (assi FRD). Ogni motore esce in 0..1.
  static MotorCommands mix(float throttle, float roll, float pitch, float yaw);

private:
  // Riporta i comandi in 0..1 senza cambiare le differenze tra i motori, o
  // riducendole in proporzione se superano 1.
  static MotorCommands saturate(MotorCommands motors);
};
