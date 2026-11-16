#include "mpu6500.h"
#include <Arduino.h>

using namespace mpu6500;

// Registri usati (Register Map MPU-6500): cerca il nome del registro per
// vedere il significato di ogni bit.
constexpr uint8_t REG_SMPLRT_DIV = 0x19;    // 25: divisore della frequenza dati
constexpr uint8_t REG_CONFIG = 0x1A;        // 26: filtro passa-basso del gyro
constexpr uint8_t REG_GYRO_CONFIG = 0x1B;   // 27: fondo scala del gyro
constexpr uint8_t REG_ACCEL_CONFIG = 0x1C;  // 28: fondo scala dell'accel
constexpr uint8_t REG_ACCEL_CONFIG2 = 0x1D; // 29: filtro passa-basso dell'accel
constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;  // 59: primo dei 14 byte di misura
constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;    // 107: sleep e sorgente del clock
constexpr uint8_t REG_WHO_AM_I = 0x75;      // 117: identità del chip

bool Mpu6500::begin(TwoWire &wire, uint8_t address) {
  this->wire = &wire;
  this->address = address;

  // Per prima cosa chiediamo al chip chi è
  whoAmIValue = 0;

  if (!readRegisters(REG_WHO_AM_I, &whoAmIValue, 1) ||
      whoAmIValue != WHO_AM_I_VALUE)
    return false;

  // L'MPU è in sleep all'accensione e quindi non ci sono misure.
  // Bisogna scrivere 0x01 nel registro PWR_MGMT_1, ovvero svegliarlo.
  if (!writeRegister(REG_PWR_MGMT_1, 0x01))
    return false;

  delay(100);

  if (!configure())
    return false;

  delay(100); // lasciamo assestare i filtri dopo la nuova configurazione

  return true;
}

// Imposta il sensore per il volo. Ogni valore viene dalla Register Map:
// cerca il nome del registro per vedere il significato di ogni bit.
bool Mpu6500::configure() {
  bool ok = true;

  // Frequenza dei dati = 1 kHz / (1 + SMPLRT_DIV). Con 0 → 1000 misure al
  // secondo, la stessa frequenza a cui le leggiamo nel loop().
  ok = ok && writeRegister(REG_SMPLRT_DIV, 0x00);

  // DLPF_CFG = 1 → filtro passa-basso del gyro a ~184 Hz. Taglia il rumore
  // ad alta frequenza (vibrazioni) ma lascia passare i movimenti del drone.
  ok = ok && writeRegister(REG_CONFIG, 0x01);

  // Bit 4-3 (GYRO_FS_SEL) = 11 → ±2000 °/s. 0x18 = 0001 1000 in binario.
  // Un drone in un flip ruota anche a 1000+ °/s: con ±250 andrebbe a fondo
  // scala.
  ok = ok && writeRegister(REG_GYRO_CONFIG, 0x18);

  // Bit 4-3 (ACCEL_FS_SEL) = 11 → ±16 g. Colpi e vibrazioni dei motori
  // possono superare abbondantemente i 2 g di fabbrica.
  ok = ok && writeRegister(REG_ACCEL_CONFIG, 0x18);

  // A_DLPF_CFG = 3 → filtro passa-basso dell'accel a ~41 Hz. L'accelerometro
  // ci serve solo per capire "dov'è il basso", che cambia lentamente: lo
  // filtriamo molto di più del gyro.
  ok = ok && writeRegister(REG_ACCEL_CONFIG2, 0x03);

  return ok;
}

bool Mpu6500::calibrateGyro(int samples) {
  // La media la calcola GyroCalibration (mpu6500_math), così si può testare
  // senza il sensore. Qui facciamo solo le letture.
  GyroCalibration calibration;

  for (int i = 0; i < samples; i++) {
    if (read())
      calibration.add(raw);

    delay(1); // aspettiamo la misura successiva (1 kHz)
  }

  calibrationReadsCount = calibration.getCount();

  // Se metà delle letture è fallita il contatto non è affidabile: meglio non
  // usare una media fatta su dati incompleti.
  if (calibration.getCount() < samples / 2)
    return false;

  offset = calibration.computeOffsetDps();
  return true;
}

bool Mpu6500::read() {
  // L'accelerometro espone 3 valori (assi x, y, z) su 6 registri consecutivi,
  // perché il sensore misura su 16 bit e ogni registro contiene un solo byte:
  // 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40.
  //
  // Subito dopo ci sono la temperatura (0x41, 0x42) e il giroscopio
  // (0x43 → 0x48). Leggiamo tutti e 14 i registri in un colpo solo, così
  // accelerometro e giroscopio appartengono alla stessa misura.
  uint8_t data[SAMPLE_BYTES]; // conterrà i 14 valori

  if (!readRegisters(REG_ACCEL_XOUT_H, data, SAMPLE_BYTES))
    return false;

  // La ricomposizione dei byte in valori a 16 bit sta in decodeSample()
  // (mpu6500_math), così si può testare senza il sensore.
  raw = decodeSample(data);

  return true;
}

Vec3 Mpu6500::getAccel() const { return convertAccelToG(raw); }

Vec3 Mpu6500::getGyro() const { return convertGyroToDps(raw, offset); }

// Restituisce true se il chip ha confermato la scrittura (endTransmission
// restituisce 0 quando il chip ha risposto con l'ACK).
bool Mpu6500::writeRegister(uint8_t reg, uint8_t value) {
  if (wire == nullptr) {
    return false; // begin() non è ancora stato chiamato
  }

  wire->beginTransmission(address);
  wire->write(reg);
  wire->write(value);
  return wire->endTransmission() == 0;
}

bool Mpu6500::readRegisters(uint8_t reg, uint8_t *buffer, size_t length) {
  if (wire == nullptr) {
    return false; // begin() non è ancora stato chiamato
  }

  wire->beginTransmission(address);
  wire->write(reg);
  wire->endTransmission(false); // false = restart

  wire->requestFrom(address, (uint8_t)length);

  // Niente Serial.print in caso di errore: questa funzione gira 1000 volte al
  // secondo e le stampe intaserebbero la seriale. Gli errori li conta chi
  // chiama read() (il loop()).
  for (size_t i = 0; i < length; ++i) {
    if (wire->available()) {
      buffer[i] = wire->read();
    } else {
      return false; // Indica un errore
    }
  }
  return true; // Lettura riuscita
}
