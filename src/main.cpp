#include "HardwareSerial.h"
#include "crsf_parser.h"
#include "esp32-hal.h"
#include <Arduino.h>
#include <Wire.h>
#include <cstdint>

// UART2 collegata alla ricevente (ELRS / Crossfire).
// CRSF viaggia a 420000 baud, 8N1. Pin di default di Serial2 sull'ESP32.
constexpr int CRSF_RX_PIN = 16; // RX dell'ESP32 <- TX della ricevente
constexpr int CRSF_TX_PIN =
    17; // TX dell'ESP32 -> RX della ricevente (telemetria)
constexpr uint32_t CRSF_BAUD = 420000;

constexpr uint32_t REPORT_INTERVAL_US = 1000000; // stampa stato ogni secondo
constexpr uint32_t LINK_TIMEOUT_US =
    500000; // nessun frame da 500 ms = link perso

constexpr uint32_t IMU_INTERVAL_US =
    1000; // leggo il sensore ogni 1 ms → 1000 volte al secondo
constexpr uint32_t PRINT_INTERVAL_US =
    100000; // stampo ogni 100 ms → 10 volte al secondo

constexpr uint8_t MPU_ADDR = 0x68;
constexpr uint8_t REG_WHO_AM_I = 0x75;
constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;
constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;

// Sensibilità dell'accelerometro con fondo scala ±2 g (impostazione di
// fabbrica): 16384 conteggi = 1 g. Dal datasheet, tabella dell'accelerometro.
constexpr float ACCEL_LSB_PER_G = 16384.0f;

// Sensibilità del giroscopio con fondo scala ±250 °/s (impostazione di
// fabbrica): 131 conteggi = 1 °/s. Dal datasheet, tabella del giroscopio.
constexpr float GYRO_LSB_PER_DPS = 131.0f;

CrsfParser crsf;

uint32_t packetsInWindow = 0;
uint32_t lastPacketUs = 0;
uint32_t lastReportUs = 0;

int16_t accelX = 0; // ultimo valore letto, da usare in tutto il programma
int16_t accelY = 0;
int16_t accelZ = 0;

int16_t gyroX = 0; // velocità di rotazione attorno a x, y, z (conteggi grezzi)
int16_t gyroY = 0;
int16_t gyroZ = 0;

uint32_t lastImuUs = 0;
uint32_t lastPrintUs = 0;
uint32_t imuReads = 0;  // letture riuscite nell'ultimo secondo
uint32_t imuErrors = 0; // letture fallite nell'ultimo secondo

// void scanI2c() {
//   Serial.println("Scanning I2C bus...");

//   int nDevices = 0;

//   for (uint8_t address = 1; address < 127; ++address) {
//     Wire.beginTransmission(address);
//     uint8_t response = Wire.endTransmission();

//     if (response == 0) {
//       Serial.printf("Found device at address 0x%02X\n", address);
//       nDevices++;
//     }
//   }

//   Serial.printf("Total devices found: %d\n", nDevices);
// }

void writeRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

bool readRegisters(uint8_t reg, uint8_t *buffer, size_t length) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false); // false = restart

  Wire.requestFrom(MPU_ADDR, (uint8_t)length);

  // Niente Serial.print in caso di errore: questa funzione gira 1000 volte al
  // secondo e le stampe intaserebbero la seriale. Gli errori li conta il
  // loop().
  for (size_t i = 0; i < length; ++i) {
    if (Wire.available()) {
      buffer[i] = Wire.read();
    } else {
      return false; // Indica un errore
    }
  }
  return true; // Lettura riuscita
}

void wakeUpMpu() {
  // l'MPU è in sleep all'accensione e quindi non ci sono misure.
  // Bisogna scrivere 0x01 nel registro REG_PWR_MGMT_1

  writeRegister(REG_PWR_MGMT_1, 0x01);
  delay(100);
}

bool readImu() {
  // L'accelerometro espone 3 valori per descrivere un'accelerazione.
  // Sono gli assi x, y, z del sensore, come disegnati sul modulo (z punta
  // verso l'alto, quindi da fermo e in piano z ≈ +16384 = 1 g). Il passaggio
  // agli assi del drone (FRD) lo faremo più avanti. Siccome i registri possono
  // contenere soltanto un byte, questi 3 valori stanno su 6 registri
  // consecutivi perché il sensore misura su 16 bit e non su 8, per avere più
  // precisione. Quindi 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40.
  //
  // Subito dopo ci sono la temperatura (0x41, 0x42) e il giroscopio
  // (0x43 → 0x48). Leggiamo tutti e 14 i registri in un colpo solo, così
  // accelerometro e giroscopio appartengono alla stessa misura.

  uint8_t data[14]; // conterrà i 14 valori
  if (!readRegisters(REG_ACCEL_XOUT_H, data, 14)) {
    return false;
  }

  // adesso ricomponiamo i valori usando lo shift a sinistra e l'OR bit a bit.
  // Il sensore restituisce i valori in big-endian, quindi il byte più
  // significativo viene prima.

  accelX = (data[0] << 8) | data[1]; // 0x3B, 0x3C
  accelY = (data[2] << 8) | data[3]; // 0x3D, 0x3E
  accelZ = (data[4] << 8) | data[5]; // 0x3F, 0x40

  // data[6], data[7] = temperatura (0x41, 0x42): per ora la saltiamo

  gyroX = (data[8] << 8) | data[9];   // 0x43, 0x44
  gyroY = (data[10] << 8) | data[11]; // 0x45, 0x46
  gyroZ = (data[12] << 8) | data[13]; // 0x47, 0x48
  return true;
}

void readCrsf() {
  // Svuota tutto quello che c'è nel buffer: feed() torna true solo sul
  // byte che chiude un frame RC valido.
  while (Serial2.available() > 0) {
    if (crsf.feed(static_cast<uint8_t>(Serial2.read()))) {
      packetsInWindow++;
      lastPacketUs = micros();
    }
  }
}

void reportStatus(uint32_t now) {
  bool linkUp = lastPacketUs != 0 && (now - lastPacketUs) < LINK_TIMEOUT_US;

  // Serial.printf("link=%s  frame/s=%lu  ch:", linkUp ? "OK " : "LOST",
  //               static_cast<unsigned long>(packetsInWindow));

  // for (int i = 0; i < CrsfParser::MAX_CHANNELS; i++)
  //   Serial.printf(" %4u", crsf.channel(i));

  // Serial.println();

  packetsInWindow = 0;
}

void setup() {
  Serial.begin(115200);
  // SDA=21, SCL=22 sull'ESP32 DevKitC. 400 kHz (fast mode), supportato
  // dall'MPU6500: una lettura da 6 byte dura ~0.25 ms invece di ~1 ms.
  Wire.begin(21, 22, 400000);

  Serial2.begin(CRSF_BAUD, SERIAL_8N1, CRSF_RX_PIN, CRSF_TX_PIN);
  Serial.println(
      "esp32-fc: in ascolto CRSF su UART2 (RX=16, TX=17, 420000 baud)");

  wakeUpMpu();
}

void loop() {
  readCrsf();

  uint32_t now = micros();

  // Veloce: lettura del sensore
  if (now - lastImuUs >= IMU_INTERVAL_US) {
    lastImuUs = now;
    if (readImu()) {
      imuReads++;
    } else {
      imuErrors++;
    }
  }

  // Medio: stampa dei valori
  if (now - lastPrintUs >= PRINT_INTERVAL_US) {
    lastPrintUs = now;

    float ax = accelX / ACCEL_LSB_PER_G;
    float ay = accelY / ACCEL_LSB_PER_G;
    float az = accelZ / ACCEL_LSB_PER_G;

    float gx = gyroX / GYRO_LSB_PER_DPS;
    float gy = gyroY / GYRO_LSB_PER_DPS;
    float gz = gyroZ / GYRO_LSB_PER_DPS;

    Serial.printf("Accel [g]: x=%6.2f y=%6.2f z=%6.2f   "
                  "Gyro [dps]: x=%7.1f y=%7.1f z=%7.1f\n",
                  ax, ay, az, gx, gy, gz);
  }

  // Lento: report ogni secondo
  if (now - lastReportUs >= REPORT_INTERVAL_US) {
    lastReportUs = now;
    reportStatus(now);
    Serial.printf("IMU: letture/s=%lu  errori/s=%lu\n", (unsigned long)imuReads,
                  (unsigned long)imuErrors);
    imuReads = 0;
    imuErrors = 0;
  }
}
