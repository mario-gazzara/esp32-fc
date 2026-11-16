#include "utils.h"

#include <Arduino.h>

#include "motors/motor.h"

uint16_t convertRcToThrottle(uint16_t channel, uint16_t rcMin, uint16_t rcMax) {
  uint16_t start = rcMin + THROTTLE_DEADBAND;

  if (channel <= start)
    return 0;
  if (channel >= rcMax)
    return Motor::THROTTLE_MAX;

  return map(channel, start + 1, rcMax, 1, Motor::THROTTLE_MAX);
}

float mapRange(float value, float inMin, float inMax, float outMin,
               float outMax) {
  float t = (value - inMin) / (inMax - inMin);
  return outMin + t * (outMax - outMin);
}
