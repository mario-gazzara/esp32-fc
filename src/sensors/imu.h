#pragma once

#include "comms/logger.h"
#include "config/settings.h"
#include "mpu6500.h"
#include "mpu6500_math.h"

// L'IMU del drone: avvia e calibra il sensore e dà accelerometro e
// giroscopio negli assi del drone (FRD), con l'allineamento di Settings.
class Imu {
public:
  Imu(Mpu6500 &sensor, const Settings &settings, Logger &logger)
      : sensor(sensor), settings(settings), logger(logger) {}

  // Avvia il sensore e calibra il giroscopio (~1 s).
  // IL DRONE DEVE STARE FERMO durante la calibrazione.
  void begin();

  // Legge una misura. false se la lettura è fallita: restano le ultime.
  bool update();

  const Vec3 &getAccel() const { return accel; } // g
  const Vec3 &getGyro() const { return gyro; }   // °/s

private:
  Mpu6500 &sensor;
  const Settings &settings;
  Logger &logger;

  Vec3 accel{};
  Vec3 gyro{};
};
