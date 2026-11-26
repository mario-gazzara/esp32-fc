#pragma once
#include <SPI.h>
#include <cstddef>
#include <cstdint>

#include "mpu6500_math.h"

// Driver dell'MPU6500 collegato in SPI. Questa classe si occupa solo di
// parlare con il sensore (SPI); i conti, cioè dai 14 byte ai valori,
// conversione in g e °/s e media della calibrazione, stanno nella libreria
// mpu6500_math, che non dipende da Arduino e si testa in locale.
//
// Non stampa niente sulla seriale: le funzioni restituiscono true/false e
// decide chi lo usa (Imu) cosa scrivere.
class Mpu6500 {
public:
  // Cosa risponde il registro WHO_AM_I di un MPU6500.
  static constexpr uint8_t WHO_AM_I_VALUE = 0x70;

  // SPI.begin() lo chiama chi lo usa (main), prima di begin().
  Mpu6500(SPIClass &spi, int csPin) : spi(spi), csPin(csPin) {}

  // Controlla WHO_AM_I, sveglia e configura il sensore per il volo.
  // false = il sensore non risponde o non è un MPU6500: controllare fili e
  // alimentazione (getWhoAmI() dice cosa ha risposto).
  bool begin();

  // Sveglia e riconfigura senza le attese di begin(): se l'MPU si è riavviato
  // è in sleep. L'offset del gyro resta. false = WHO_AM_I sbagliato dopo.
  bool restore();

  // Reset completo del chip (DEVICE_RESET) e riconfigurazione. Blocca il loop
  // ~200 ms: solo da disarmato.
  bool reset();

  // Rilegge WHO_AM_I: WHO_AM_I_VALUE = il sensore risponde.
  uint8_t probe();


  // Legge accelerometro e giroscopio in un colpo solo e aggiorna i valori di
  // getAccel() e getGyro(). false = lettura fallita: restano quelli di prima.
  bool read();

  // Solo il giroscopio (~340 µs invece di ~535): l'accelerometro resta quello
  // dell'ultima read().
  bool readGyro();

  Vec3 getAccel() const; // in g
  Vec3 getGyro() const;  // in °/s, con l'offset della calibrazione già tolto

  Vec3 getGyroOffset() const { return offset; } // in °/s

  // L'ultima misura in conteggi grezzi, per la calibrazione.
  const mpu6500::RawSample &getRaw() const { return raw; }

  // Da qui in poi getGyro() toglie questo offset (°/s).
  void setGyroOffset(const Vec3 &gyroOffset) { offset = gyroOffset; }


  // Valore letto da begin() nel registro WHO_AM_I (0 = nessuna risposta).
  uint8_t getWhoAmI() const { return whoAmIValue; }

private:
  bool configure();
  bool writeRegister(uint8_t reg, uint8_t value);
  // sensorData = registri di misura, gli unici che si possono leggere veloci.
  bool readRegisters(uint8_t reg, uint8_t *buffer, size_t length,
                     bool sensorData = false);

  SPIClass &spi;
  int csPin;
  uint8_t whoAmIValue = 0;

  mpu6500::RawSample raw = {}; // ultima misura letta da read()

  // Offset del giroscopio dato da setGyroOffset(), in °/s. Parte da 0:
  // finché non si calibra, non si corregge niente.
  Vec3 offset = {0, 0, 0};
};
