#include "HardwareSerial.h"
#include "battery_monitor.h"
#include "crsf_parser.h"
#include "esp32-hal.h"
#include "fc_link.h"
#include "fc_protocol.h"
#include "interval.h"
#include "mpu6500.h"
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <cstdint>

constexpr const char *FIRMWARE = "esp32-fc";

// Seriale USB verso il PC (monitor di PlatformIO o interfaccia web).
// 921600 baud: ~92 KB/s, abbastanza anche per l'IMU a 1 kHz (~32 KB/s).
// Deve coincidere con monitor_speed in platformio.ini.
constexpr uint32_t USB_BAUD = 921600;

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

constexpr uint32_t REPORT_INTERVAL_US = 1000000; // statistiche ogni secondo

constexpr uint32_t IMU_INTERVAL_US =
    1000; // leggo il sensore ogni 1 ms → 1000 volte al secondo
constexpr uint32_t PRINT_INTERVAL_US =
    100000; // stampo ogni 100 ms → 10 volte al secondo (solo modalità testo)

// Batteria: partitore 100k (verso la batteria) / 10k (verso massa), nodo
// centrale su GPIO34. GPIO34 è sull'ADC1, che funziona anche con il WiFi
// acceso (l'ADC2 no), ed è solo ingresso: non può mandare tensione per errore.
constexpr uint8_t BATTERY_PIN = 34;
// (R1 + R2) / R2 = (100k + 10k) / 10k. Da sostituire con il valore calibrato:
// tensione vera della batteria (tester) / tensione sul pin.
constexpr float BATTERY_DIVIDER = 11.0f;

// Calibrazione: quante letture mediare all'avvio (1 ogni ms → ~1 secondo).
constexpr int GYRO_CALIBRATION_SAMPLES = 1000;

// Impostazioni salvate nella flash (NVS): restano anche da spento.
constexpr const char *SETTINGS_NAMESPACE = "alphaflight";
constexpr const char *ALIGNMENT_KEY = "align";

// Come è montato l'MPU6500 (vedi boardAlignmentFromCode): si sceglie
// dall'interfaccia web, pagina Assetto. Finché non lo si imposta vale 0,
// freccia X del chip verso il muso e faccia in su.
constexpr uint8_t DEFAULT_ALIGNMENT = 0;

CrsfParser crsf;
Mpu6500 imu;
Link pcLink;
Preferences settings;
BatteryMonitor battery(BATTERY_PIN, BATTERY_DIVIDER);

// Allineamento in uso: il codice (0-7) e gli assi che ne derivano.
uint8_t alignmentCode = DEFAULT_ALIGNMENT;
BoardAlignment alignment = boardAlignmentFromCode(DEFAULT_ALIGNMENT);

// Temporizzatori del loop(): ognuno scatta una volta per periodo.
Interval imuTimer(IMU_INTERVAL_US);
Interval printTimer(PRINT_INTERVAL_US);
Interval reportTimer(REPORT_INTERVAL_US);

// Statistiche dell'ultimo secondo, azzerate a ogni report.
uint32_t imuReads = 0;   // letture IMU riuscite
uint32_t imuErrors = 0;  // letture IMU fallite
uint32_t crsfFrames = 0; // frame RC validi dalla ricevente
uint32_t loopMaxUs = 0;  // giro di loop più lungo

// Frame RC del secondo appena concluso. crsfFrames riparte da 0 a ogni
// report, quindi in telemetria mandiamo questo valore, che resta fermo
// per tutto il secondo successivo.
uint32_t crsfFramesLastSecond = 0;

// Avvia il sensore e calibra il giroscopio, dicendo com'è andata.
// IL SENSORE DEVE STARE FERMO durante la calibrazione (~1 secondo).
void startImu() {
  if (!imu.begin(Wire)) {
    // WHO_AM_I = 0x00: nessuna risposta (fili, alimentazione).
    // Un altro valore: risponde un chip diverso dall'MPU6500.
    pcLink.log(fcp::LogLevel::Error,
               "MPU6500 non risponde (WHO_AM_I=0x%02X, atteso 0x%02X): "
               "controlla fili e alimentazione",
               imu.whoAmI(), Mpu6500::WHO_AM_I_VALUE);
    return;
  }

  pcLink.log(fcp::LogLevel::Info,
             "Calibrazione giroscopio: non muovere il sensore...");

  if (!imu.calibrateGyro(GYRO_CALIBRATION_SAMPLES)) {
    pcLink.log(fcp::LogLevel::Error,
               "Calibrazione fallita: solo %d letture riuscite su %d",
               imu.calibrationReads(), GYRO_CALIBRATION_SAMPLES);
    return;
  }

  Vec3 offset = imu.gyroOffset();

  pcLink.log(fcp::LogLevel::Info,
             "Offset gyro [dps]: x=%.2f y=%.2f z=%.2f (%d letture)", offset.x,
             offset.y, offset.z, imu.calibrationReads());
}

void readCrsf() {
  // Svuota tutto quello che c'è nel buffer: il parser aggiorna i canali
  // (crsf.channel(i)) ogni volta che completa un frame RC valido.
  while (Serial2.available() > 0) {
    if (crsf.feed(static_cast<uint8_t>(Serial2.read())))
      crsfFrames++;
  }
}

// ---------- modalità binaria: telemetria per l'interfaccia ----------

void sendTelemetry(uint32_t now) {
  if (pcLink.shouldSendImu(now)) {
    Vec3 a = toBody(imu.accel(), alignment); // in g, assi FRD
    Vec3 g = toBody(imu.gyro(), alignment);  // in °/s, assi FRD

    pcLink.sendImu({now, a.x, a.y, a.z, g.x, g.y, g.z});
  }

  if (pcLink.shouldSendRc(now)) {
    fcp::RcMsg msg;
    msg.timeUs = now;

    for (int i = 0; i < fcp::CHANNELS; i++)
      msg.channels[i] = crsf.channel(i);

    msg.framesPerSecond = uint16_t(crsfFramesLastSecond);

    pcLink.sendRc(msg);
  }
}

void sendStatus() {
  fcp::StatusMsg msg;
  msg.imuReads = uint16_t(imuReads);
  msg.imuErrors = uint16_t(imuErrors);
  msg.loopMaxUs = uint16_t(loopMaxUs > 0xFFFF ? 0xFFFF : loopMaxUs);

  msg.uptimeMs = millis();
  pcLink.sendStatus(msg);
}

void sendBattery() {
  fcp::BatteryMsg msg;
  // In millivolt, arrotondati: 24.35 V → 24350.
  msg.voltageMv = uint16_t(battery.voltage() * 1000.0f + 0.5f);
  msg.pinMv = uint16_t(battery.pinMilliVolts() + 0.5f);
  pcLink.sendBattery(msg);
}

// ---------- modalità testo: stampe per il monitor di PlatformIO ----------

void printImuAndChannels() {
  // In g e °/s, assi FRD; il gyro ha già l'offset della calibrazione tolto.
  Vec3 a = toBody(imu.accel(), alignment);
  Vec3 g = toBody(imu.gyro(), alignment);

  Serial.printf("Accel [g]: x=%6.2f y=%6.2f z=%6.2f   "
                "Gyro [dps]: x=%7.1f y=%7.1f z=%7.1f\n",
                a.x, a.y, a.z, g.x, g.y, g.z);

  // Canali CRSF grezzi: da 172 a 1811, 992 al centro. Tutti a 0 vuol dire
  // che dalla ricevente non è ancora arrivato nessun frame valido.
  Serial.print("CH:");

  for (int i = 0; i < CrsfParser::MAX_CHANNELS; i++)
    Serial.printf(" %4u", crsf.channel(i));

  Serial.println();
}

void printStatus() {
  Serial.printf("IMU: letture/s=%lu errori/s=%lu   CRSF: frame/s=%lu   "
                "loop max=%lu us\n",
                (unsigned long)imuReads, (unsigned long)imuErrors,
                (unsigned long)crsfFrames, (unsigned long)loopMaxUs);
  Serial.printf("Batteria: %.2f V (pin %.0f mV)\n", battery.voltage(),
                battery.pinMilliVolts());
}

void useAlignment(uint8_t code) {
  alignmentCode = code;
  alignment = boardAlignmentFromCode(code);
  pcLink.setConfig({alignmentCode});
}

// Legge l'allineamento salvato. Un valore rovinato (fuori scala) vale come
// non impostato.
void loadSettings() {
  settings.begin(SETTINGS_NAMESPACE, false);

  uint8_t code = settings.getUChar(ALIGNMENT_KEY, DEFAULT_ALIGNMENT);
  if (code >= fcp::ALIGNMENT_COUNT)
    code = DEFAULT_ALIGNMENT;

  useAlignment(code);
}

// L'interfaccia ha scelto un altro allineamento: lo si usa subito, lo si
// salva in flash e lo si conferma (useAlignment manda CONFIG).
void applyAlignmentRequest() {
  uint8_t code;
  if (!pcLink.takeAlignmentRequest(code))
    return;

  // putUChar scrive in flash solo se il valore è cambiato.
  settings.putUChar(ALIGNMENT_KEY, code);
  useAlignment(code);

  pcLink.log(fcp::LogLevel::Info, "Allineamento IMU impostato a %u",
             unsigned(code));
}

void setup() {
  // Senza buffer la Serial ha solo la FIFO hardware da 128 byte: una stampa
  // più lunga fa aspettare il loop finché i byte non sono partiti. Con 1024
  // byte printf copia nel buffer e torna subito, e Link può controllare se un
  // frame ci sta prima di mandarlo. Va impostato prima di begin().
  Serial.setTxBufferSize(1024);
  Serial.begin(USB_BAUD);
  pcLink.begin(Serial, FIRMWARE);
  loadSettings();

  // Una lettura dell'IMU (14 byte) dura ~0.4 ms a 400 kHz invece di ~1.6 ms
  // a 100 kHz: con una lettura ogni ms, a 100 kHz non ci staremmo.
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ);

  Serial2.begin(CRSF_BAUD, SERIAL_8N1, CRSF_RX_PIN, CRSF_TX_PIN);

  battery.begin();

  pcLink.log(fcp::LogLevel::Info,
             "%s: in ascolto CRSF su UART2 (RX=%d, TX=%d, %lu baud)", FIRMWARE,
             CRSF_RX_PIN, CRSF_TX_PIN, (unsigned long)CRSF_BAUD);

  startImu();
}

void loop() {
  uint32_t now = micros();

  readCrsf();         // canali dalla ricevente
  pcLink.update(now); // comandi dal PC: HELLO, SET_STREAMS, timeout
  applyAlignmentRequest();
  battery.update(); // misura davvero solo ogni 100 ms

  // Veloce: lettura del sensore, sempre a 1 kHz, collegati o no
  if (imuTimer.ready(now)) {
    if (imu.read()) {
      imuReads++;
    } else {
      imuErrors++;
    }
  }

  // Con l'interfaccia collegata si parla in binario, alle frequenze che ha
  // chiesto lei. Senza, si stampa testo come prima.
  if (pcLink.connected()) {
    sendTelemetry(now);
  } else if (printTimer.ready(now)) {
    printImuAndChannels();
  }

  // Lento: statistiche ogni secondo
  if (reportTimer.ready(now)) {
    crsfFramesLastSecond = crsfFrames;

    if (pcLink.connected()) {
      sendStatus();
      sendBattery();
    } else {
      printStatus();
    }

    imuReads = 0;
    imuErrors = 0;
    crsfFrames = 0;
    loopMaxUs = 0;
  }

  uint32_t loopUs = micros() - now;
  if (loopUs > loopMaxUs)
    loopMaxUs = loopUs;
}
