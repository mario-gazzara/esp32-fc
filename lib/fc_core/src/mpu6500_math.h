#pragma once
#include <cstdint>

// Vettore a 3 componenti (x, y, z) in unità fisiche (g, °/s, ...).
// Per ora sta qui perché lo usa solo l'IMU; quando arriveranno stima
// d'assetto e PID lo sposteremo in un file suo.
struct Vec3 {
  float x, y, z;
};

// Da quale asse del chip prendere un asse del drone, e con che segno.
enum class Axis : uint8_t { X, Y, Z };

struct AxisMap {
  Axis from;   // asse del chip
  int8_t sign; // +1 o -1
};

// Come è montato il chip sul drone: per ogni asse del drone (FRD: x avanti,
// y destra, z giù) dice quale asse del chip leggere. È l'"allineamento
// scheda" di Betaflight. Si ricava a mano: da fermo l'accelerometro segna
// +1 g sull'asse che punta al cielo.
struct BoardAlignment {
  AxisMap forward;
  AxisMap right;
  AxisMap down;
};

// Da assi del chip ad assi del drone. Vale per accelerometro e giroscopio:
// sono assi fisici dello stesso chip.
Vec3 convertToBody(const Vec3 &chip, const BoardAlignment &alignment);

// I montaggi possibili, numerati come li sceglie l'interfaccia (0-7):
//   bit 0-1: dove punta la freccia X stampata sul chip, rispetto al muso
//            (0 avanti, 1 destra, 2 dietro, 3 sinistra)
//   bit 2:   chip capovolto (componenti verso il basso)
// Sono i giri di 90° e il capovolgimento: niente angoli intermedi. Di un
// valore oltre 7 contano solo i 3 bit bassi.
BoardAlignment getBoardAlignment(uint8_t code);

// Parte "pura" del driver MPU6500: niente Arduino, niente Wire, solo conti.
// Per questo si può testare in locale sul Mac (pio test -e native).
// La parte che parla con il sensore è la classe Mpu6500 (lib/mpu6500).
namespace mpu6500 {

// Byte letti in un colpo solo a partire da ACCEL_XOUT_H (0x3B):
// 6 di accelerometro, 2 di temperatura, 6 di giroscopio.
constexpr int SAMPLE_BYTES = 14;

// Solo il giroscopio, da GYRO_XOUT_H (0x43): 6 byte invece di 14.
constexpr int GYRO_BYTES = 6;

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

// Ricompone i 6 byte del solo giroscopio (data[0] = registro 0x43).
RawVec3 decodeGyro(const uint8_t *data);

// Da conteggi grezzi a g.
Vec3 convertAccelToG(const RawSample &raw);

// Da conteggi grezzi a °/s, togliendo l'offset (anche lui in °/s) misurato
// in calibrazione.
Vec3 convertGyroToDps(const RawSample &raw, const Vec3 &offset);

// Media delle letture del giroscopio fatte da fermo. Con il sensore immobile
// il gyro dovrebbe leggere 0, quindi la media di tante letture è proprio il
// suo errore fisso (offset). La deviazione standard dice se era davvero
// fermo: il rumore da solo resta sotto 0.2 °/s.
class GyroCalibration {
public:
  void add(const RawSample &raw);
  int getCount() const { return samples; }

  // Offset in °/s. Senza letture restituisce 0 (niente divisione per zero).
  Vec3 computeOffsetDps() const;

  // La deviazione standard più alta dei tre assi, in °/s. Senza letture 0.
  float computeDeviationDps() const;

private:
  // int32_t perché la somma di 1000 valori a 16 bit non ci sta in un
  // int16_t. Ci stanno fino a 65536 letture a fondo scala.
  int32_t sumX = 0;
  int32_t sumY = 0;
  int32_t sumZ = 0;
  // I quadrati arrivano a 2^30 l'uno: servono 64 bit.
  int64_t sumSqX = 0;
  int64_t sumSqY = 0;
  int64_t sumSqZ = 0;
  int samples = 0;
};

} // namespace mpu6500
