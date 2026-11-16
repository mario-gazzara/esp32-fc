#include "motor.h"

#include <algorithm>
#include <cmath>

#include "utils/utils.h"

using namespace std;

void Motor::setNormalizedThrottle(float throttle) {
  // I float possono uscire di poco da 0..1 (es. -0.0000001).
  float clamped = clamp(throttle, 0.0f, 1.0f);
  float idle = IDLE * THROTTLE_MAX;
  float scaled = mapRange(clamped, 0.0f, 1.0f, idle, THROTTLE_MAX);

  setThrottle(uint16_t(round(scaled)));
}
