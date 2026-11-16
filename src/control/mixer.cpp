#include "mixer.h"

#include <algorithm>

#include "utils/utils.h"

float Mixer::normalizeThrottle(uint16_t channel) {
  uint16_t clamped = std::clamp(channel, RC_MIN, RC_MAX);

  return mapRange(clamped, RC_MIN, RC_MAX, 0.0f, 1.0f);
}

float Mixer::normalizeStick(uint16_t channel) const {
  return normalizeAxis(channel, deadband);
}

float Mixer::normalizeYaw(uint16_t channel) const {
  return normalizeAxis(channel, yawDeadband);
}

float Mixer::normalizeAxis(uint16_t channel, uint8_t deadband) {
  uint16_t clamped = std::clamp(channel, RC_MIN, RC_MAX);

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
