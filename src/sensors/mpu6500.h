#pragma once
#include <Wire.h>
#include <cstddef>
#include <cstdint>

#include "mpu6500_math.h"

// Driver dell'MPU6500 collegato in I2C. Questa classe si occupa solo di
// parlare con il sensore (Wire); i conti, cioè dai 14 byte ai valori,
// conversione in g e °/s e media della calibrazione, stanno nella libreria
// mpu6500_math, che non dipende da Arduino e si testa in locale.
//
// Non stampa niente sulla seriale: le funzioni restituiscono true/false e
// decide chi lo usa (Imu) cosa scrivere.
class Mpu6500 {
public:
  // Indirizzo I2C con il pin AD0 (ADD sul modulo) a massa o scollegato.
  // Con AD0 a 3.3 V diventa 0x69.
  static constexpr uint8_t DEFAULT_ADDRESS = 0x68;

  // Cosa risponde il registro WHO_AM_I di un MPU6500.
  static constexpr uint8_t WHO_AM_I_VALUE = 0x70;

  explicit Mpu6500(TwoWire &wire, uint8_t address = DEFAULT_ADDRESS)
      : wire(wire), address(address) {}

  // Controlla WHO_AM_I, sveglia e configura il sensore per il volo.
  // false = il sensore non risponde o non è un MPU6500: controllare fili e
  // alimentazione (getWhoAmI() dice cosa ha risposto).
  bool begin();

  // Misura l'offset del giroscopio facendo la media di "samples" letture,
  // una ogni ms. IL SENSORE DEVE STARE FERMO durante la calibrazione.
  // false = più di metà delle letture è fallita: l'offset resta quello di
  // prima.
  bool calibrateGyro(int samples = 1000);

  // Legge accelerometro e giroscopio in un colpo solo e aggiorna i valori di
  // getAccel() e getGyro(). false = lettura fallita: restano quelli di prima.
  bool read();

  Vec3 getAccel() const; // in g
  Vec3 getGyro() const;  // in °/s, con l'offset della calibrazione già tolto

  Vec3 getGyroOffset() const { return offset; } // in °/s

  // Letture riuscite durante l'ultima calibrateGyro().
  int getCalibrationReads() const { return calibrationReadsCount; }

  // Valore letto da begin() nel registro WHO_AM_I (0 = nessuna risposta).
  uint8_t getWhoAmI() const { return whoAmIValue; }

private:
  bool configure();
  bool writeRegister(uint8_t reg, uint8_t value);
  bool readRegisters(uint8_t reg, uint8_t *buffer, size_t length);

  TwoWire &wire;
  uint8_t address;
  uint8_t whoAmIValue = 0;
  int calibrationReadsCount = 0;

  mpu6500::RawSample raw = {}; // ultima misura letta da read()

  // Offset del giroscopio misurato da calibrateGyro(), in °/s. Parte da 0:
  // finché non si calibra, non si corregge niente.
  Vec3 offset = {0, 0, 0};
};
