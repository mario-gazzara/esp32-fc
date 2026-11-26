#include "pid.h"

#include <algorithm>
#include <cmath>

using namespace std;

float Pid::update(float setpoint, float measurement, float dt,
                  const PidGains &gains) {
  if (dt <= 0.0f)
    return 0.0f;

  float error = setpoint - measurement;

  iTerm = clamp(iTerm + gains.ki * error * dt, -integralLimit, integralLimit);

  // D sulla misura, non sull'errore: quando lo stick si muove di colpo il
  // setpoint salta ma il drone no, e i motori non prendono un calcio.
  if (hasPrevious) {
    float derivative = -(measurement - previousMeasurement) / dt;

    // La derivata amplifica il rumore del gyro: filtro passa-basso (PT1).
    float rc = 1.0f / (2.0f * float(M_PI) * dCutoffHz);
    float alpha = dt / (rc + dt);
    dFiltered += alpha * (derivative - dFiltered);
  }

  previousMeasurement = measurement;
  hasPrevious = true;

  pTerm = gains.kp * error;
  dTerm = gains.kd * dFiltered;
  return clamp(pTerm + iTerm + dTerm, -outputLimit, outputLimit);
}

void Pid::reset() {
  iTerm = 0.0f;
  pTerm = 0.0f;
  dTerm = 0.0f;
  dFiltered = 0.0f;
  previousMeasurement = 0.0f;
  hasPrevious = false;
}
