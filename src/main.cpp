#include "HardwareSerial.h"
#include "crsf_parser.h"
#include "esp32-hal.h"
#include "mpu6500.h"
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

// Calibrazione: quante letture mediare all'avvio (1 ogni ms → ~1 secondo).
constexpr int GYRO_CALIBRATION_SAMPLES = 1000;

CrsfParser crsf;
Mpu6500 imu;

uint32_t packetsInWindow = 0;
uint32_t lastPacketUs = 0;
uint32_t lastReportUs = 0;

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

// Avvia il sensore e calibra il giroscopio, stampando com'è andata.
// IL SENSORE DEVE STARE FERMO durante la calibrazione (~1 secondo).
void startImu() {
  if (!imu.begin(Wire)) {
    // WHO_AM_I = 0x00: nessuna risposta (fili, alimentazione).
    // Un altro valore: risponde un chip diverso dall'MPU6500.
    Serial.printf("MPU6500 non risponde (WHO_AM_I=0x%02X, atteso 0x%02X): "
                  "controlla fili e alimentazione\n",
                  imu.whoAmI(), Mpu6500::WHO_AM_I_VALUE);

    return;
  }

  Serial.println("Calibrazione giroscopio: non muovere il sensore...");

  if (!imu.calibrateGyro(GYRO_CALIBRATION_SAMPLES)) {
    Serial.printf("Calibrazione fallita: solo %d letture riuscite su %d\n",
                  imu.calibrationReads(), GYRO_CALIBRATION_SAMPLES);

    return;
  }

  Vec3 offset = imu.gyroOffset();

  Serial.printf("Offset gyro [dps]: x=%.2f y=%.2f z=%.2f (%d letture)\n",
                offset.x, offset.y, offset.z, imu.calibrationReads());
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

  startImu();
}

void loop() {
  readCrsf();

  uint32_t now = micros();

  // Veloce: lettura del sensore
  if (now - lastImuUs >= IMU_INTERVAL_US) {
    lastImuUs = now;
    if (imu.read()) {
      imuReads++;
    } else {
      imuErrors++;
    }
  }

  // Medio: stampa dei valori
  if (now - lastPrintUs >= PRINT_INTERVAL_US) {
    lastPrintUs = now;

    Vec3 a = imu.accel(); // in g
    Vec3 g = imu.gyro();  // in °/s, offset della calibrazione già tolto

    Serial.printf("Accel [g]: x=%6.2f y=%6.2f z=%6.2f   "
                  "Gyro [dps]: x=%7.1f y=%7.1f z=%7.1f\n",
                  a.x, a.y, a.z, g.x, g.y, g.z);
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
