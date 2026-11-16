#pragma once
#include <Arduino.h>
#include <cstdint>

// Contatori del loop per le statistiche che vanno in telemetria.
class LoopStats {
public:
  struct Counts {
    uint32_t imuReads;   // letture IMU riuscite
    uint32_t imuErrors;  // letture IMU fallite
    uint32_t crsfFrames; // frame RC validi dalla ricevente
    uint32_t loopMaxUs;  // giro di loop più lungo
  };

  void countImuRead(bool ok) {
    if (ok)
      counts.imuReads++;
    else
      counts.imuErrors++;
  }

  void countCrsfFrames(int frames) { counts.crsfFrames += frames; }

  // A fine loop, con il micros() di inizio giro.
  void measureLoop(uint32_t startUs) {
    uint32_t loopUs = micros() - startUs;
    if (loopUs > counts.loopMaxUs)
      counts.loopMaxUs = loopUs;
  }

  // I contatori dall'ultima volta che sono stati presi; poi ripartono da 0.
  Counts takeCounts() {
    Counts taken = counts;
    counts = {};
    return taken;
  }

private:
  Counts counts{};
};
