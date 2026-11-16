#include "utils.h"

float mapRange(float value, float inMin, float inMax, float outMin,
               float outMax) {
  float t = (value - inMin) / (inMax - inMin);
  return outMin + t * (outMax - outMin);
}
