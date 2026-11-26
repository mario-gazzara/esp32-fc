#include "imu.h"

using namespace mpu6500;

namespace {

// Calibrazione: quante letture mediare (1 ogni ms → 2 secondi).
constexpr int GYRO_CALIBRATION_SAMPLES = 2000;

// Deviazione standard oltre cui il drone si è mosso e si ricomincia. Da fermo
// il rumore è ~0.1 °/s.
constexpr float GYRO_MAX_DEVIATION_DPS = 0.5f;

// Il PID usa solo il gyro: l'accelerometro (assetto, pagina Allineamento)
// basta una volta ogni 10 letture, cioè 100 volte al secondo.
constexpr int ACCEL_EVERY = 10;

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

  startCalibration();
}

bool Imu::update(bool armed) {
  takeCalibrationRequest(armed);

  bool withAccel = ++reads % ACCEL_EVERY == 0;

  if (!(withAccel ? sensor.read() : sensor.readGyro())) {
    onFailure(armed);
    return false;
  }

  if (failures >= RECOVER_AFTER)
    logger.logInfo("Gyro di nuovo ok dopo %lu letture fallite",
                   (unsigned long)failures);
  failures = 0;
  resets = 0;

  if (withAccel)
    accel = convertToBody(sensor.getAccel(), settings.getAlignment());

  Vec3 raw = sensor.getGyro();
  checkFrozen(raw);
  gyro = convertToBody(raw, settings.getAlignment());

  if (calibrating)
    addCalibrationSample();
  return true;
}

void Imu::takeCalibrationRequest(bool armed) {
  if (!link.takeGyroCalibrationRequest())
    return;

  if (armed) {
    logger.logWarning("Calibrazione gyro rifiutata: prima disarma");
    return;
  }

  startCalibration();
}

void Imu::startCalibration() {
  calibration = GyroCalibration{};
  calibrating = true;
  logger.logInfo("Calibrazione gyro: non muovere il drone (2 s)...");
}

void Imu::addCalibrationSample() {
  // MPU in sleep: tutti zeri, che sembrerebbero un drone fermissimo.
  if (frozen >= FROZEN_AFTER) {
    calibration = GyroCalibration{};
    return;
  }

  calibration.add(sensor.getRaw());
  if (calibration.getCount() < GYRO_CALIBRATION_SAMPLES)
    return;

  float deviation = calibration.computeDeviationDps();
  if (deviation > GYRO_MAX_DEVIATION_DPS) {
    logger.logWarning("Calibrazione gyro: drone in movimento (%.2f °/s), "
                      "riprovo",
                      deviation);
    calibration = GyroCalibration{};
    return;
  }

  Vec3 offset = calibration.computeOffsetDps();
  sensor.setGyroOffset(offset);
  calibrating = false;
  calibrated = true;
  logger.logInfo("Offset gyro [dps]: x=%.2f y=%.2f z=%.2f (deviazione %.2f)",
                 offset.x, offset.y, offset.z, deviation);
}

void Imu::onFailure(bool armed) {
  if (++failures == RECOVER_AFTER)
    logFailure();

  if (!canRecover(failures, RECOVER_AFTER))
    return;

  if (sensor.restore() || armed)
    return;

  uint32_t now = millis();
  if (resets > 0 && now - lastResetMs < RESET_INTERVAL_MS)
    return;

  lastResetMs = now;
  resetSensor();
}

void Imu::logFailure() {
  logger.logWarning("Gyro: %lu letture fallite di fila. WHO_AM_I=0x%02X",
                    (unsigned long)failures, sensor.probe());
}

// Solo il primo esito: se non basta, ripetere ogni secondo non cambia.
void Imu::resetSensor() {
  bool ok = sensor.reset();
  if (resets++ > 0)
    return;

  if (ok)
    logger.logInfo("Reset completo dell'MPU riuscito");
  else
    logger.logError("Reset completo dell'MPU fallito: WHO_AM_I=0x%02X. Serve "
                    "togliere corrente",
                    sensor.probe());
}

void Imu::checkFrozen(const Vec3 &raw) {
  bool same = raw.x == lastRaw.x && raw.y == lastRaw.y && raw.z == lastRaw.z;
  lastRaw = raw;

  if (!same) {
    if (frozen >= FROZEN_AFTER)
      logger.logInfo("Gyro di nuovo vivo dopo %lu letture uguali",
                     (unsigned long)frozen);
    frozen = 0;
    return;
  }

  if (++frozen == FROZEN_AFTER)
    logger.logWarning("Gyro fermo da %lu letture: risveglio l'MPU",
                      (unsigned long)frozen);

  if (canRecover(frozen, FROZEN_AFTER))
    sensor.restore();
}

// Al primo superamento della soglia subito, poi ogni RECOVER_INTERVAL_MS.
bool Imu::canRecover(uint32_t count, uint32_t threshold) {
  if (count < threshold)
    return false;

  uint32_t now = millis();
  if (count > threshold && now - lastRecoverMs < RECOVER_INTERVAL_MS)
    return false;

  lastRecoverMs = now;
  return true;
}
