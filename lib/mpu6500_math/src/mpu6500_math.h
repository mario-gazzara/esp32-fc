#pragma once
#include <cstdint>

// Vettore a 3 componenti (x, y, z) in unità fisiche (g, °/s, ...).
// Per ora sta qui perché lo usa solo l'IMU; quando arriveranno stima
// d'assetto e PID lo sposteremo in un file suo.
struct Vec3 {
  float x, y, z;
};

// Parte "pura" del driver MPU6500: niente Arduino, niente Wire, solo conti.
// Per questo si può testare in locale sul Mac (pio test -e native).
// La parte che parla con il sensore è la classe Mpu6500 (lib/mpu6500).
namespace mpu6500 {

// Byte letti in un colpo solo a partire da ACCEL_XOUT_H (0x3B):
// 6 di accelerometro, 2 di temperatura, 6 di giroscopio.
constexpr int SAMPLE_BYTES = 14;

// Sensibilità dell'accelerometro con fondo scala ±16 g (impostato da
// Mpu6500::begin()): 2048 conteggi = 1 g. Dal datasheet, tabella
// dell'accelerometro. (Con il ±2 g di fabbrica erano 16384.)
constexpr float ACCEL_LSB_PER_G = 2048.0f;

// Sensibilità del giroscopio con fondo scala ±2000 °/s (impostato da
// Mpu6500::begin()): 16.4 conteggi = 1 °/s. Dal datasheet, tabella del
// giroscopio. (Con il ±250 °/s di fabbrica erano 131.)
constexpr float GYRO_LSB_PER_DPS = 16.4f;

// Tre valori grezzi a 16 bit, così come escono dal sensore (conteggi).
struct RawVec3 {
  int16_t x, y, z;
};

// Una misura completa: accelerometro e giroscopio letti insieme.
struct RawSample {
  RawVec3 accel;
  RawVec3 gyro;
};

// Ricompone i 14 byte letti dal sensore (data[0] = registro 0x3B) nei valori
// a 16 bit di accelerometro e giroscopio.
RawSample decodeSample(const uint8_t *data);

// Da conteggi grezzi a g.
Vec3 accelToG(const RawSample &raw);

// Da conteggi grezzi a °/s, togliendo l'offset (anche lui in °/s) misurato
// in calibrazione.
Vec3 gyroToDps(const RawSample &raw, const Vec3 &offset);

// Media delle letture del giroscopio fatte da fermo. Con il sensore immobile
// il gyro dovrebbe leggere 0, quindi la media di tante letture è proprio il
// suo errore fisso (offset).
class GyroCalibration {
public:
  void add(const RawSample &raw);
  int count() const { return samples; }

  // Offset in °/s. Senza letture restituisce 0 (niente divisione per zero).
  Vec3 offsetDps() const;

private:
  // int32_t perché la somma di 1000 valori a 16 bit non ci sta in un
  // int16_t. Ci stanno fino a 65536 letture a fondo scala.
  int32_t sumX = 0;
  int32_t sumY = 0;
  int32_t sumZ = 0;
  int samples = 0;
};

} // namespace mpu6500
