#include "imu.h"

namespace {

// Calibrazione: quante letture mediare all'avvio (1 ogni ms → ~1 secondo).
constexpr int GYRO_CALIBRATION_SAMPLES = 1000;

} // namespace

void Imu::begin() {
  if (!sensor.begin()) {
    // WHO_AM_I = 0x00: nessuna risposta (fili, alimentazione).
    // Un altro valore: risponde un chip diverso dall'MPU6500.
    logger.logError("MPU6500 non risponde (WHO_AM_I=0x%02X, atteso 0x%02X): "
                    "controlla fili e alimentazione",
                    sensor.getWhoAmI(), Mpu6500::WHO_AM_I_VALUE);
    return;
  }

  logger.logInfo("Calibrazione giroscopio: non muovere il sensore...");

  if (!sensor.calibrateGyro(GYRO_CALIBRATION_SAMPLES)) {
    logger.logError("Calibrazione fallita: solo %d letture riuscite su %d",
                    sensor.getCalibrationReads(), GYRO_CALIBRATION_SAMPLES);
    return;
  }

  Vec3 offset = sensor.getGyroOffset();

  logger.logInfo("Offset gyro [dps]: x=%.2f y=%.2f z=%.2f (%d letture)",
                 offset.x, offset.y, offset.z, sensor.getCalibrationReads());
}

bool Imu::update() {
  if (!sensor.read())
    return false;

  accel = convertToBody(sensor.getAccel(), settings.getAlignment());
  gyro = convertToBody(sensor.getGyro(), settings.getAlignment());
  return true;
}
