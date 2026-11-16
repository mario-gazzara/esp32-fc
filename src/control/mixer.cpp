#include "mixer.h"

#include <algorithm>

#include "utils/utils.h"

using namespace std;

namespace {

// Coefficienti per motore: gas, rollio, beccheggio, imbardata.
struct MotorMix {
  float throttle, roll, pitch, yaw;
};

constexpr MotorMix QUAD_X[MOTOR_COUNT] = {
    {1, -1, -1, -1}, // M1 dietro destra, orario
    {1, -1, 1, 1},   // M2 davanti destra, antiorario
    {1, 1, -1, 1},   // M3 dietro sinistra, antiorario
    {1, 1, 1, -1},   // M4 davanti sinistra, orario
};

} // namespace

float Mixer::normalizeThrottle(uint16_t channel) {
  uint16_t clamped = clamp(channel, RC_MIN, RC_MAX);

  return mapRange(clamped, RC_MIN, RC_MAX, 0.0f, 1.0f);
}

float Mixer::normalizeStick(uint16_t channel) const {
  return normalizeAxis(channel, deadband);
}

float Mixer::normalizeYaw(uint16_t channel) const {
  return normalizeAxis(channel, yawDeadband);
}

float Mixer::normalizeAxis(uint16_t channel, uint8_t deadband) {
  uint16_t clamped = clamp(channel, RC_MIN, RC_MAX);

  uint16_t deadLow = RC_CENTER - deadband;
  uint16_t deadHigh = RC_CENTER + deadband;

  if (clamped >= deadLow && clamped <= deadHigh)
    return 0.0f;

  // Le due metà si mappano separatamente: 992 non è a metà esatta tra 172 e
  // 1811, così il centro vale comunque 0.0.
  if (clamped > deadHigh)
    return mapRange(clamped, deadHigh, RC_MAX, 0.0f, 1.0f);

  return mapRange(clamped, RC_MIN, deadLow, -1.0f, 0.0f);
}

MotorCommands Mixer::mix(float throttle, float roll, float pitch, float yaw) {
  MotorCommands motors;

  for (size_t m = 0; m < MOTOR_COUNT; m++) {
    const MotorMix &motorMix = QUAD_X[m];
    motors[m] = motorMix.throttle * throttle + motorMix.roll * roll +
                motorMix.pitch * pitch + motorMix.yaw * yaw;
  }

  return saturate(motors);
}

MotorCommands Mixer::saturate(MotorCommands motors) {
  auto [minIt, maxIt] = minmax_element(motors.begin(), motors.end());
  float minVal = *minIt;
  float maxVal = *maxIt;
  float dist = maxVal - minVal;

  if (dist > 1.0f) {
    float scale = 1.0f / dist;
    for (float &m : motors)
      m = minVal + (m - minVal) * scale;

    // La riduzione non cambia l'ordine: minimo e massimo sono negli stessi
    // posti.
    minVal = *minIt;
    maxVal = *maxIt;
  }

  // Ora la distanza è al massimo 1, quindi serve al più uno spostamento.
  if (maxVal > 1.0f) {
    float excess = maxVal - 1.0f;
    for (float &m : motors)
      m -= excess;
  } else if (minVal < 0.0f) {
    float deficit = -minVal;
    for (float &m : motors)
      m += deficit;
  }

  return motors;
}
