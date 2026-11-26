#include "mpu6500_math.h"

#include <algorithm>
#include <cmath>

using namespace std;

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
  // agli assi del drone (FRD) lo fa convertToBody().
  raw.accel.x = readBigEndian16(&data[0]); // 0x3B, 0x3C
  raw.accel.y = readBigEndian16(&data[2]); // 0x3D, 0x3E
  raw.accel.z = readBigEndian16(&data[4]); // 0x3F, 0x40

  // data[6], data[7] = temperatura (0x41, 0x42): per ora la saltiamo

  raw.gyro = decodeGyro(&data[8]); // da 0x43

  return raw;
}

RawVec3 decodeGyro(const uint8_t *data) {
  return {readBigEndian16(&data[0]),  // 0x43, 0x44
          readBigEndian16(&data[2]),  // 0x45, 0x46
          readBigEndian16(&data[4])}; // 0x47, 0x48
}

Vec3 convertAccelToG(const RawSample &raw) {
  return {raw.accel.x / ACCEL_LSB_PER_G, raw.accel.y / ACCEL_LSB_PER_G,
          raw.accel.z / ACCEL_LSB_PER_G};
}

Vec3 convertGyroToDps(const RawSample &raw, const Vec3 &offset) {
  return {raw.gyro.x / GYRO_LSB_PER_DPS - offset.x,
          raw.gyro.y / GYRO_LSB_PER_DPS - offset.y,
          raw.gyro.z / GYRO_LSB_PER_DPS - offset.z};
}

void GyroCalibration::add(const RawSample &raw) {
  sumX += raw.gyro.x;
  sumY += raw.gyro.y;
  sumZ += raw.gyro.z;
  sumSqX += int64_t(raw.gyro.x) * raw.gyro.x;
  sumSqY += int64_t(raw.gyro.y) * raw.gyro.y;
  sumSqZ += int64_t(raw.gyro.z) * raw.gyro.z;
  samples++;
}

Vec3 GyroCalibration::computeOffsetDps() const {
  if (samples == 0) {
    return {0, 0, 0};
  }

  // Media in conteggi grezzi, poi conversione in °/s.
  return {(float)sumX / samples / GYRO_LSB_PER_DPS,
          (float)sumY / samples / GYRO_LSB_PER_DPS,
          (float)sumZ / samples / GYRO_LSB_PER_DPS};
}

namespace {

// Varianza = media dei quadrati - quadrato della media. In double: i due
// termini sono grandi e quasi uguali, in float si perderebbe la differenza.
double deviationCounts(int32_t sum, int64_t sumSq, int samples) {
  double mean = double(sum) / samples;
  double variance = double(sumSq) / samples - mean * mean;
  return sqrt(max(variance, 0.0));
}

} // namespace

float GyroCalibration::computeDeviationDps() const {
  if (samples == 0)
    return 0.0f;

  double deviation = max({deviationCounts(sumX, sumSqX, samples),
                               deviationCounts(sumY, sumSqY, samples),
                               deviationCounts(sumZ, sumSqZ, samples)});
  return float(deviation / GYRO_LSB_PER_DPS);
}

} // namespace mpu6500

// Il valore dell'asse del chip scelto da "map", con il suo segno.
static float pick(const Vec3 &chip, const AxisMap &map) {
  float value = 0;

  switch (map.from) {
  case Axis::X:
    value = chip.x;
    break;
  case Axis::Y:
    value = chip.y;
    break;
  case Axis::Z:
    value = chip.z;
    break;
  }

  return map.sign * value;
}

Vec3 convertToBody(const Vec3 &chip, const BoardAlignment &alignment) {
  return {pick(chip, alignment.forward), pick(chip, alignment.right),
          pick(chip, alignment.down)};
}

BoardAlignment getBoardAlignment(uint8_t code) {
  // Ricavati a mano dagli assi del chip visti dal drone: z del chip verso
  // l'alto (o verso il basso se capovolto), x dove dice la freccia, y di
  // conseguenza (y = z × x, come in ogni terna destrorsa). I test controllano
  // che ognuno sia una rotazione vera e che la freccia finisca dove deve.
  static const BoardAlignment ALIGNMENTS[8] = {
      // faccia in su
      {{Axis::X, +1}, {Axis::Y, -1}, {Axis::Z, -1}}, // 0: X avanti
      {{Axis::Y, +1}, {Axis::X, +1}, {Axis::Z, -1}}, // 1: X a destra
      {{Axis::X, -1}, {Axis::Y, +1}, {Axis::Z, -1}}, // 2: X dietro
      {{Axis::Y, -1}, {Axis::X, -1}, {Axis::Z, -1}}, // 3: X a sinistra
      // capovolto
      {{Axis::X, +1}, {Axis::Y, +1}, {Axis::Z, +1}}, // 4: X avanti
      {{Axis::Y, -1}, {Axis::X, +1}, {Axis::Z, +1}}, // 5: X a destra
      {{Axis::X, -1}, {Axis::Y, -1}, {Axis::Z, +1}}, // 6: X dietro
      {{Axis::Y, +1}, {Axis::X, -1}, {Axis::Z, +1}}, // 7: X a sinistra
  };

  return ALIGNMENTS[code & 7];
}
