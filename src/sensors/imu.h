#pragma once

#include "comms/fc_link.h"
#include "comms/logger.h"
#include "config/settings.h"
#include "mpu6500.h"
#include "mpu6500_math.h"

// L'IMU del drone: avvia e calibra il sensore e dà accelerometro e
// giroscopio negli assi del drone (FRD), con l'allineamento di Settings.
// Se il gyro resta fermo (l'MPU si è riavviato ed è in sleep) lo risveglia;
// se non torna, da disarmato fa un reset completo dell'MPU.
//
// La calibrazione del gyro (lo zero) si fa all'avvio e quando la chiede
// l'interfaccia, solo da disarmato. Dura 2 s di letture con il drone fermo:
// se si muove ricomincia da capo.
class Imu {
public:
  Imu(Mpu6500 &sensor, const Settings &settings, Link &link, Logger &logger)
      : sensor(sensor), settings(settings), link(link), logger(logger) {}

  // Avvia il sensore e la calibrazione, che va avanti dentro update().
  void begin();

  // Legge una misura e porta avanti la calibrazione. false se la lettura è
  // fallita: restano le ultime.
  bool update(bool armed);

  // Calibrato, letture che riescono e gyro vivo: si può armare.
  bool isWorking() const {
    return calibrated && !calibrating && failures < RECOVER_AFTER &&
           frozen < FROZEN_AFTER;
  }

  bool isCalibrating() const { return calibrating; }

  const Vec3 &getAccel() const { return accel; } // g
  const Vec3 &getGyro() const { return gyro; }   // °/s

private:
  // Letture fallite di fila (~5 ms) prima di risvegliare l'MPU.
  static constexpr uint32_t RECOVER_AFTER = 5;
  // Fra due sblocchi: con l'MPU staccato non rallenta il loop.
  static constexpr uint32_t RECOVER_INTERVAL_MS = 50;
  // Fra due reset completi, che bloccano il loop 100 ms.
  static constexpr uint32_t RESET_INTERVAL_MS = 1000;
  // Letture del gyro identiche di fila (~20 ms): sveglio il rumore cambia
  // sempre qualche bit, in sleep l'MPU dà sempre zero.
  static constexpr uint32_t FROZEN_AFTER = 20;

  void takeCalibrationRequest(bool armed);
  void startCalibration();
  void addCalibrationSample();
  void onFailure(bool armed);
  void logFailure();
  void resetSensor();
  void checkFrozen(const Vec3 &raw);
  bool canRecover(uint32_t count, uint32_t threshold);

  Mpu6500 &sensor;
  const Settings &settings;
  Link &link;
  Logger &logger;

  Vec3 accel{};
  Vec3 gyro{};
  uint32_t reads = 0;
  uint32_t failures = 0; // di fila
  uint32_t frozen = 0;   // letture uguali di fila
  Vec3 lastRaw{};
  uint32_t lastRecoverMs = 0;
  uint32_t lastResetMs = 0;
  uint32_t resets = 0; // reset completi da quando le letture falliscono
  bool calibrated = false;
  bool calibrating = false;
  mpu6500::GyroCalibration calibration;
};
