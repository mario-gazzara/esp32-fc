#pragma once
#include <Arduino.h>

#include "fc_link.h"
#include "interval.h"
#include "mpu6500_math.h"

// Dati del drone: frame binari se l'interfaccia è collegata (alle frequenze
// che chiede lei), altrimenti testo sulla Serial.
class Telemetry {
public:
  // Contatori dell'ultimo secondo.
  struct Stats {
    uint32_t imuReads;
    uint32_t imuErrors;
    uint32_t crsfFrames;
    uint32_t loopMaxUs;
  };

  void begin(Stream &serial, Link &link);

  // A ogni giro di loop: mandano solo quando è ora.
  void sendImu(uint32_t nowUs, const Vec3 &accel, const Vec3 &gyro);
  void sendRc(uint32_t nowUs, const uint16_t *channels,
              uint16_t framesPerSecond);

  // Una volta al secondo.
  void sendStats(const Stats &stats);
  void sendBattery(float voltage, float pinMilliVolts);

private:
  static constexpr uint32_t TEXT_INTERVAL_US = 100000; // testo ogni 100 ms

  Stream *serial = nullptr;
  Link *link = nullptr;
  Interval imuTextTimer{TEXT_INTERVAL_US};
  Interval rcTextTimer{TEXT_INTERVAL_US};
};
