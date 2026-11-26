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
constexpr uint8_t REG_GYRO_XOUT_H = 0x43;   // 67: primo dei 6 byte del gyro
constexpr uint8_t REG_SIGNAL_PATH_RESET = 0x68; // 104: reset di gyro/accel/temp
constexpr uint8_t REG_USER_CTRL = 0x6A;     // 106: bit 4 = I2C_IF_DIS
constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;    // 107: sleep e sorgente del clock
constexpr uint8_t REG_WHO_AM_I = 0x75;      // 117: identità del chip

// Bit 7 del primo byte: 1 = lettura, 0 = scrittura.
constexpr uint8_t READ_FLAG = 0x80;

// 1 MHz vale per tutti i registri; il datasheet permette fino a 20 MHz solo
// per leggere le misure. Provato fino a 26 MHz senza errori: oltre i 10 il
// guadagno è di pochi µs, e 10 lascia margine contro i disturbi dei motori.
const SPISettings SPI_SETTINGS(1000000, MSBFIRST, SPI_MODE0);
const SPISettings SPI_SENSOR_SETTINGS(10000000, MSBFIRST, SPI_MODE0);

bool Mpu6500::begin() {
  pinMode(csPin, OUTPUT);
  digitalWrite(csPin, HIGH);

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

// In SPI le scritture non hanno conferma: si controlla rileggendo WHO_AM_I.
bool Mpu6500::restore() {
  writeRegister(REG_PWR_MGMT_1, 0x01);
  configure();
  return probe() == WHO_AM_I_VALUE;
}

bool Mpu6500::reset() {
  // Bit 7 di PWR_MGMT_1 = DEVICE_RESET: tutti i registri ai valori di
  // fabbrica. Il datasheet chiede 100 ms prima di parlargli di nuovo.
  writeRegister(REG_PWR_MGMT_1, 0x80);
  delay(100);

  // In SPI il datasheet chiede anche il reset dei percorsi dei segnali.
  writeRegister(REG_SIGNAL_PATH_RESET, 0x07);
  delay(100);
  return restore();
}

uint8_t Mpu6500::probe() {
  uint8_t value = 0;
  readRegisters(REG_WHO_AM_I, &value, 1);
  return value;
}

// Imposta il sensore per il volo. Ogni valore viene dalla Register Map:
// cerca il nome del registro per vedere il significato di ogni bit.
bool Mpu6500::configure() {
  bool ok = true;

  // I2C_IF_DIS: spegne l'I2C, così i disturbi su SDA/SCL non vengono presi
  // per comandi I2C. Sta qui perché reset() lo cancella.
  ok = ok && writeRegister(REG_USER_CTRL, 0x10);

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

bool Mpu6500::read() {
  // L'accelerometro espone 3 valori (assi x, y, z) su 6 registri consecutivi,
  // perché il sensore misura su 16 bit e ogni registro contiene un solo byte:
  // 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40.
  //
  // Subito dopo ci sono la temperatura (0x41, 0x42) e il giroscopio
  // (0x43 → 0x48). Leggiamo tutti e 14 i registri in un colpo solo, così
  // accelerometro e giroscopio appartengono alla stessa misura.
  uint8_t data[SAMPLE_BYTES]; // conterrà i 14 valori

  if (!readRegisters(REG_ACCEL_XOUT_H, data, SAMPLE_BYTES, true))
    return false;

  // La ricomposizione dei byte in valori a 16 bit sta in decodeSample()
  // (mpu6500_math), così si può testare senza il sensore.
  raw = decodeSample(data);

  return true;
}

bool Mpu6500::readGyro() {
  uint8_t data[GYRO_BYTES];

  if (!readRegisters(REG_GYRO_XOUT_H, data, GYRO_BYTES, true))
    return false;

  raw.gyro = decodeGyro(data);
  return true;
}

Vec3 Mpu6500::getAccel() const { return convertAccelToG(raw); }

Vec3 Mpu6500::getGyro() const { return convertGyroToDps(raw, offset); }

// beginTransaction prima di abbassare CS: imposta clock e mode prima che il
// sensore inizi ad ascoltare.
//
// In SPI il sensore non conferma niente: le due funzioni riescono sempre. Un
// sensore staccato si riconosce dai dati (Imu::checkFrozen) o da probe().
bool Mpu6500::writeRegister(uint8_t reg, uint8_t value) {
  spi.beginTransaction(SPI_SETTINGS);
  digitalWrite(csPin, LOW);
  spi.transfer(reg);
  spi.transfer(value);
  digitalWrite(csPin, HIGH);
  spi.endTransaction();
  return true;
}

// Il sensore passa da solo al registro successivo: i byte arrivano in fila.
// transfer(buffer, length) manda gli zeri e mette al loro posto i byte
// ricevuti, tutto in un colpo invece che uno alla volta.
bool Mpu6500::readRegisters(uint8_t reg, uint8_t *buffer, size_t length,
                            bool sensorData) {
  spi.beginTransaction(sensorData ? SPI_SENSOR_SETTINGS : SPI_SETTINGS);
  digitalWrite(csPin, LOW);
  spi.transfer(reg | READ_FLAG);
  memset(buffer, 0, length);
  spi.transfer(buffer, length);
  digitalWrite(csPin, HIGH);
  spi.endTransaction();
  return true;
}
