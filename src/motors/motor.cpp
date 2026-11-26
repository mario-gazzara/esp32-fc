#include "motor.h"

#include <algorithm>
#include <cmath>

#include "utils/utils.h"

using namespace std;

uint16_t Motor::setNormalizedThrottle(float throttle) {
  // I float possono uscire di poco da 0..1 (es. -0.0000001).
  float clamped = clamp(throttle, 0.0f, 1.0f);
  float idle = IDLE * THROTTLE_MAX;
  float scaled = mapRange(clamped, 0.0f, 1.0f, idle, THROTTLE_MAX);

  uint16_t value = uint16_t(round(scaled));
  setThrottle(value);
  return value;
}
