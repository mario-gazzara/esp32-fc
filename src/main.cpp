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

// Registri di configurazione (Register Map MPU-6500).
constexpr uint8_t REG_SMPLRT_DIV = 0x19;    // 25: divisore della frequenza dati
constexpr uint8_t REG_CONFIG = 0x1A;        // 26: filtro passa-basso del gyro
constexpr uint8_t REG_GYRO_CONFIG = 0x1B;   // 27: fondo scala del gyro
constexpr uint8_t REG_ACCEL_CONFIG = 0x1C;  // 28: fondo scala dell'accel
constexpr uint8_t REG_ACCEL_CONFIG2 = 0x1D; // 29: filtro passa-basso dell'accel

// Sensibilità dell'accelerometro con fondo scala ±16 g (impostato in
// configureMpu()): 2048 conteggi = 1 g. Dal datasheet, tabella
// dell'accelerometro. (Con il ±2 g di fabbrica erano 16384.)
constexpr float ACCEL_LSB_PER_G = 2048.0f;

// Sensibilità del giroscopio con fondo scala ±2000 °/s (impostato in
// configureMpu()): 16.4 conteggi = 1 °/s. Dal datasheet, tabella del
// giroscopio. (Con il ±250 °/s di fabbrica erano 131.)
constexpr float GYRO_LSB_PER_DPS = 16.4f;

// Calibrazione: quante letture mediare all'avvio (1 ogni ms → ~1 secondo).
constexpr int GYRO_CALIBRATION_SAMPLES = 1000;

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

// Offset del giroscopio misurati da calibrateGyro(), in conteggi grezzi.
// Partono da 0: finché non si calibra, non si corregge niente.
float gyroOffsetX = 0;
float gyroOffsetY = 0;
float gyroOffsetZ = 0;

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

// Restituisce true se il chip ha confermato la scrittura (endTransmission
// restituisce 0 quando il chip ha risposto con l'ACK).
bool writeRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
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

// Imposta il sensore per il volo. Ogni valore viene dalla Register Map:
// cerca il nome del registro per vedere il significato di ogni bit.
bool configureMpu() {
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

bool readImu() {
  // L'accelerometro espone 3 valori per descrivere un'accelerazione.
  // Sono gli assi x, y, z del sensore, come disegnati sul modulo (z punta
  // verso l'alto, quindi da fermo e in piano z ≈ 1 g). Il passaggio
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

// Misura l'offset del giroscopio: con il sensore fermo dovrebbe leggere 0,
// quindi la media di tante letture è proprio il suo errore fisso.
// IL SENSORE DEVE STARE FERMO durante la calibrazione (~1 secondo).
bool calibrateGyro() {
  Serial.println("Calibrazione giroscopio: non muovere il sensore...");

  // int32_t perché la somma di 1000 valori a 16 bit non ci sta in un int16_t.
  int32_t sumX = 0;
  int32_t sumY = 0;
  int32_t sumZ = 0;
  int samples = 0;

  for (int i = 0; i < GYRO_CALIBRATION_SAMPLES; i++) {
    if (readImu()) {
      sumX += gyroX;
      sumY += gyroY;
      sumZ += gyroZ;
      samples++;
    }
    delay(1); // aspettiamo la misura successiva (1 kHz)
  }

  // Se metà delle letture è fallita il contatto non è affidabile: meglio non
  // usare una media fatta su dati incompleti.
  if (samples < GYRO_CALIBRATION_SAMPLES / 2) {
    Serial.printf("Calibrazione fallita: solo %d letture riuscite su %d\n",
                  samples, GYRO_CALIBRATION_SAMPLES);
    return false;
  }

  gyroOffsetX = (float)sumX / samples;
  gyroOffsetY = (float)sumY / samples;
  gyroOffsetZ = (float)sumZ / samples;

  Serial.printf("Offset gyro [dps]: x=%.2f y=%.2f z=%.2f (%d letture)\n",
                gyroOffsetX / GYRO_LSB_PER_DPS, gyroOffsetY / GYRO_LSB_PER_DPS,
                gyroOffsetZ / GYRO_LSB_PER_DPS, samples);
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

  if (!configureMpu()) {
    Serial.println("Errore nella configurazione dell'MPU6500 (contatto?)");
  }
  delay(100); // lasciamo assestare i filtri dopo la nuova configurazione

  calibrateGyro();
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

    // Togliamo l'offset misurato in calibrazione, poi convertiamo in °/s.
    float gx = (gyroX - gyroOffsetX) / GYRO_LSB_PER_DPS;
    float gy = (gyroY - gyroOffsetY) / GYRO_LSB_PER_DPS;
    float gz = (gyroZ - gyroOffsetZ) / GYRO_LSB_PER_DPS;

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
