#include "HardwareSerial.h"
#include "crsf_parser.h"
#include "esp32-hal.h"
#include "interval.h"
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

// I2C: pin di default di Wire sull'ESP32. 400 kHz (fast mode), supportato
// dall'MPU6500.
constexpr int I2C_SDA_PIN = 21;
constexpr int I2C_SCL_PIN = 22;
constexpr uint32_t I2C_FREQ_HZ = 400000;

constexpr uint32_t REPORT_INTERVAL_US = 1000000; // stampa stato ogni secondo

constexpr uint32_t IMU_INTERVAL_US =
    1000; // leggo il sensore ogni 1 ms → 1000 volte al secondo
constexpr uint32_t PRINT_INTERVAL_US =
    100000; // stampo ogni 100 ms → 10 volte al secondo

// Calibrazione: quante letture mediare all'avvio (1 ogni ms → ~1 secondo).
constexpr int GYRO_CALIBRATION_SAMPLES = 1000;

CrsfParser crsf;
Mpu6500 imu;

// Temporizzatori del loop(): ognuno scatta una volta per periodo.
Interval imuTimer(IMU_INTERVAL_US);
Interval printTimer(PRINT_INTERVAL_US);
Interval reportTimer(REPORT_INTERVAL_US);

uint32_t imuReads = 0;  // letture riuscite nell'ultimo secondo
uint32_t imuErrors = 0; // letture fallite nell'ultimo secondo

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
  // Svuota tutto quello che c'è nel buffer: il parser aggiorna i canali
  // (crsf.channel(i)) ogni volta che completa un frame RC valido.
  while (Serial2.available() > 0) {
    crsf.feed(static_cast<uint8_t>(Serial2.read()));
  }
}

void setup() {
  Serial.begin(115200);
  // Una lettura dell'IMU (14 byte) dura ~0.4 ms a 400 kHz invece di ~1.6 ms
  // a 100 kHz: con una lettura ogni ms, a 100 kHz non ci staremmo.
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ);

  Serial2.begin(CRSF_BAUD, SERIAL_8N1, CRSF_RX_PIN, CRSF_TX_PIN);

  Serial.println(
      "esp32-fc: in ascolto CRSF su UART2 (RX=16, TX=17, 420000 baud)");

  startImu();
}

void loop() {
  readCrsf();

  uint32_t now = micros();

  // Veloce: lettura del sensore
  if (imuTimer.ready(now)) {
    if (imu.read()) {
      imuReads++;
    } else {
      imuErrors++;
    }
  }

  // Medio: stampa dei valori
  if (printTimer.ready(now)) {
    Vec3 a = imu.accel(); // in g
    Vec3 g = imu.gyro();  // in °/s, offset della calibrazione già tolto

    Serial.printf("Accel [g]: x=%6.2f y=%6.2f z=%6.2f   "
                  "Gyro [dps]: x=%7.1f y=%7.1f z=%7.1f\n",
                  a.x, a.y, a.z, g.x, g.y, g.z);
  }

  // Lento: report ogni secondo
  if (reportTimer.ready(now)) {
    Serial.printf("IMU: letture/s=%lu  errori/s=%lu\n", (unsigned long)imuReads,
                  (unsigned long)imuErrors);
    imuReads = 0;
    imuErrors = 0;
  }
}
