#include "mpu6500_math.h"

namespace mpu6500 {

// Il sensore misura su 16 bit, ma ogni registro contiene un solo byte: ogni
// valore sta su due registri consecutivi. Il sensore restituisce i valori in
// big-endian, quindi il byte più significativo viene prima: lo spostiamo di 8
// bit a sinistra e gli affianchiamo il secondo con l'OR bit a bit.
//
// Il cast a int16_t rende negativi i valori sopra 0x7FFF (complemento a due):
// 0xFFFF → -1, 0x8000 → -32768. È così che il sensore indica una rotazione o
// un'accelerazione nel verso opposto.
static int16_t readBigEndian16(const uint8_t *bytes) {
  return static_cast<int16_t>((bytes[0] << 8) | bytes[1]);
}

RawSample decodeSample(const uint8_t *data) {
  RawSample raw;

  // Accelerometro: gli assi x, y, z del sensore, come disegnati sul modulo
  // (z punta verso l'alto, quindi da fermo e in piano z ≈ 1 g). Il passaggio
  // agli assi del drone (FRD) lo faremo più avanti.
  raw.accel.x = readBigEndian16(&data[0]); // 0x3B, 0x3C
  raw.accel.y = readBigEndian16(&data[2]); // 0x3D, 0x3E
  raw.accel.z = readBigEndian16(&data[4]); // 0x3F, 0x40

  // data[6], data[7] = temperatura (0x41, 0x42): per ora la saltiamo

  raw.gyro.x = readBigEndian16(&data[8]);  // 0x43, 0x44
  raw.gyro.y = readBigEndian16(&data[10]); // 0x45, 0x46
  raw.gyro.z = readBigEndian16(&data[12]); // 0x47, 0x48

  return raw;
}

Vec3 accelToG(const RawSample &raw) {
  return {raw.accel.x / ACCEL_LSB_PER_G, raw.accel.y / ACCEL_LSB_PER_G,
          raw.accel.z / ACCEL_LSB_PER_G};
}

Vec3 gyroToDps(const RawSample &raw, const Vec3 &offset) {
  return {raw.gyro.x / GYRO_LSB_PER_DPS - offset.x,
          raw.gyro.y / GYRO_LSB_PER_DPS - offset.y,
          raw.gyro.z / GYRO_LSB_PER_DPS - offset.z};
}

void GyroCalibration::add(const RawSample &raw) {
  sumX += raw.gyro.x;
  sumY += raw.gyro.y;
  sumZ += raw.gyro.z;
  samples++;
}

Vec3 GyroCalibration::offsetDps() const {
  if (samples == 0) {
    return {0, 0, 0};
  }

  // Media in conteggi grezzi, poi conversione in °/s.
  return {(float)sumX / samples / GYRO_LSB_PER_DPS,
          (float)sumY / samples / GYRO_LSB_PER_DPS,
          (float)sumZ / samples / GYRO_LSB_PER_DPS};
}

} // namespace mpu6500
