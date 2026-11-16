#include "HardwareSerial.h"
#include "comms/fc_link.h"
#include "comms/logger.h"
#include "comms/telemetry.h"
#include "control/arm_guard.h"
#include "control/mixer.h"
#include "esp32-hal.h"
#include "fc_protocol.h"
#include "interval.h"
#include "motors/dshot.h"
#include "pins.h"
#include "radio/receiver.h"
#include "sensors/battery_monitor.h"
#include "sensors/mpu6500.h"
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <cstdint>
#include <iterator>

constexpr const char *FIRMWARE = "esp32-fc";

// Seriale USB verso il PC (monitor di PlatformIO o interfaccia web).
// 921600 baud: ~92 KB/s, abbastanza anche per l'IMU a Ø kHz (~32 KB/s).
// Deve coincidere con monitor_speed in platformio.ini.
constexpr uint32_t USB_BAUD = 921600;

// I2C a 400 kHz (fast mode), supportato dall'MPU6500.
constexpr uint32_t I2C_FREQ_HZ = 400000;

constexpr uint32_t REPORT_INTERVAL_US = 1000000; // statistiche ogni secondo

constexpr uint32_t IMU_INTERVAL_US =
    1000; // leggo il sensore ogni 1 ms → 1000 volte al secondo

// Batteria: partitore 100k (verso la batteria) / 10k (verso massa).
// (R1 + R2) / R2 = (100k + 10k) / 10k. Da sostituire con il valore calibrato:
// tensione vera della batteria (tester) / tensione sul pin.
constexpr float BATTERY_DIVIDER = 11.0f;

// Calibrazione: quante letture mediare all'avvio (1 ogni ms → ~1 secondo).
constexpr int GYRO_CALIBRATION_SAMPLES = 1000;

// Impostazioni salvate nella flash (NVS): restano anche da spento.
constexpr const char *SETTINGS_NAMESPACE = "alphaflight";
constexpr const char *ALIGNMENT_KEY = "align";
constexpr const char *DEADBAND_KEY = "deadband";
constexpr const char *YAW_DEADBAND_KEY = "yaw_deadband";
constexpr const char *CHANNEL_MAP_KEY = "channel_map";

// Come è montato l'MPU6500 (vedi getBoardAlignment): si sceglie
// dall'interfaccia web, pagina Assetto. Finché non lo si imposta vale 0,
// freccia X del chip verso il muso e faccia in su.
constexpr uint8_t DEFAULT_ALIGNMENT = 0;

// Zona morta degli stick (pagina Ricevente): 0 come in Betaflight.
constexpr uint8_t DEFAULT_DEADBAND = 0;

// Canali della radio (pagina Ricevente), da 0: ordine AETR e armamento su
// CH5 (AUX1).
constexpr fcp::ChannelMapMsg DEFAULT_CHANNEL_MAP{0, 1, 2, 3, 4};

// Motori: ESC in DShot300 (DShot600 dava scatti con i fili della breadboard).
constexpr DshotSpeed MOTOR_SPEED = DshotSpeed::DShot300;

Mpu6500 imu;
Link pcLink;
Logger logger;
Receiver receiver;
ArmGuard armGuard(logger);
Mixer mixer;
Telemetry telemetry;
Preferences settings;
BatteryMonitor battery(BATTERY_PIN, BATTERY_DIVIDER);

Dshot motors[MOTOR_COUNT] = {
    Dshot(MOTOR_PINS[0], MOTOR_SPEED),
    Dshot(MOTOR_PINS[1], MOTOR_SPEED),
    Dshot(MOTOR_PINS[2], MOTOR_SPEED),
    Dshot(MOTOR_PINS[3], MOTOR_SPEED),
};

// Impostazioni in uso, come le vede l'interfaccia (CONFIG).
fcp::ConfigMsg config{DEFAULT_ALIGNMENT, DEFAULT_DEADBAND, DEFAULT_DEADBAND,
                      DEFAULT_CHANNEL_MAP};

// Gli assi che derivano da config.alignment.
BoardAlignment alignment = getBoardAlignment(DEFAULT_ALIGNMENT);

// Ultima lettura dell'IMU negli assi del drone (FRD): g e °/s.
Vec3 accel;
Vec3 gyro;

// Temporizzatori del loop(): ognuno scatta una volta per periodo.
Interval imuTimer(IMU_INTERVAL_US);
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
    logger.logError("MPU6500 non risponde (WHO_AM_I=0x%02X, atteso 0x%02X): "
                    "controlla fili e alimentazione",
                    imu.getWhoAmI(), Mpu6500::WHO_AM_I_VALUE);
    return;
  }

  logger.logInfo("Calibrazione giroscopio: non muovere il sensore...");

  if (!imu.calibrateGyro(GYRO_CALIBRATION_SAMPLES)) {
    logger.logError("Calibrazione fallita: solo %d letture riuscite su %d",
                    imu.getCalibrationReads(), GYRO_CALIBRATION_SAMPLES);
    return;
  }

  Vec3 offset = imu.getGyroOffset();

  logger.logInfo("Offset gyro [dps]: x=%.2f y=%.2f z=%.2f (%d letture)",
                 offset.x, offset.y, offset.z, imu.getCalibrationReads());
}

// Configura l'RMT per ogni motore.
void startMotors() {
  for (size_t m = 0; m < std::size(motors); m++) {
    if (!motors[m].begin())
      logger.logError("Motore %u: RMT non avviato", unsigned(m + 1));
  }
}

// Da armato manda ai motori il mix di gas e stick, da disarmato li ferma.
// L'ESC vuole frame di continuo: va chiamata sempre, anche da disarmato.
void updateMotors() {
  if (!armGuard.isArmed()) {
    for (Dshot &motor : motors)
      motor.stop();

    return;
  }

  const fcp::ChannelMapMsg &channelMap = config.channelMap;
  float throttle =
      Mixer::normalizeThrottle(receiver.getChannel(channelMap.throttle));
  float roll = mixer.normalizeStick(receiver.getChannel(channelMap.roll));
  // Stick avanti = muso giù, cioè pitch negativo negli assi FRD.
  float pitch = -mixer.normalizeStick(receiver.getChannel(channelMap.pitch));
  float yaw = mixer.normalizeYaw(receiver.getChannel(channelMap.yaw));

  // Senza PID gli stick vanno dritti al mixer: solo per il test al banco,
  // senza eliche.
  MotorCommands commands = Mixer::mix(throttle, roll, pitch, yaw);

  for (size_t m = 0; m < MOTOR_COUNT; m++)
    motors[m].setNormalizedThrottle(commands[m]);
}

void useAlignment(uint8_t code) {
  config.alignment = code;
  alignment = getBoardAlignment(code);
  pcLink.setConfig(config);
}

void useDeadband(const fcp::DeadbandMsg &deadband) {
  config.deadband = deadband.deadband;
  config.yawDeadband = deadband.yawDeadband;
  mixer.setDeadband(deadband.deadband);
  mixer.setYawDeadband(deadband.yawDeadband);
  pcLink.setConfig(config);
}

void useChannelMap(const fcp::ChannelMapMsg &channelMap) {
  config.channelMap = channelMap;
  pcLink.setConfig(config);
}

// Legge la mappa dei canali salvata: mancante o non valida vale AETR.
fcp::ChannelMapMsg loadChannelMap() {
  fcp::ChannelMapMsg channelMap;
  size_t read = settings.getBytes(CHANNEL_MAP_KEY, &channelMap,
                                  sizeof(channelMap));

  if (read != sizeof(channelMap) || !fcp::isValidChannelMap(channelMap))
    return DEFAULT_CHANNEL_MAP;
  return channelMap;
}

// Legge una zona morta salvata: fuori scala vale come non impostata.
uint8_t loadDeadband(const char *key) {
  uint8_t value = settings.getUChar(key, DEFAULT_DEADBAND);
  return value > fcp::MAX_DEADBAND ? DEFAULT_DEADBAND : value;
}

// Legge le impostazioni salvate. Un valore rovinato (fuori scala) vale come
// non impostato.
void loadSettings() {
  settings.begin(SETTINGS_NAMESPACE, false);

  uint8_t code = settings.getUChar(ALIGNMENT_KEY, DEFAULT_ALIGNMENT);
  if (code >= fcp::ALIGNMENT_COUNT)
    code = DEFAULT_ALIGNMENT;

  useAlignment(code);
  useDeadband({loadDeadband(DEADBAND_KEY), loadDeadband(YAW_DEADBAND_KEY)});
  useChannelMap(loadChannelMap());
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

  logger.logInfo("Allineamento IMU impostato a %u", unsigned(code));
}

// Come applyAlignmentRequest, per la zona morta degli stick.
void applyDeadbandRequest() {
  fcp::DeadbandMsg deadband;

  if (!pcLink.takeDeadbandRequest(deadband))
    return;

  settings.putUChar(DEADBAND_KEY, deadband.deadband);
  settings.putUChar(YAW_DEADBAND_KEY, deadband.yawDeadband);
  useDeadband(deadband);

  logger.logInfo("Zona morta impostata: roll/pitch %u, yaw %u",
                 unsigned(deadband.deadband), unsigned(deadband.yawDeadband));
}

// Come applyAlignmentRequest, per la mappa dei canali.
void applyChannelMapRequest() {
  fcp::ChannelMapMsg channelMap;

  if (!pcLink.takeChannelMapRequest(channelMap))
    return;

  settings.putBytes(CHANNEL_MAP_KEY, &channelMap, sizeof(channelMap));
  useChannelMap(channelMap);

  // +1: nell'interfaccia e sulla radio i canali partono da CH1.
  logger.logInfo("Canali: roll CH%u, pitch CH%u, gas CH%u, yaw CH%u, arm CH%u",
                 channelMap.roll + 1u, channelMap.pitch + 1u,
                 channelMap.throttle + 1u, channelMap.yaw + 1u,
                 channelMap.arm + 1u);
}

void setup() {
  // Senza buffer la Serial ha solo la FIFO hardware da 128 byte: una stampa
  // più lunga fa aspettare il loop finché i byte non sono partiti. Con 1024
  // byte printf copia nel buffer e torna subito, e Link può controllare se un
  // frame ci sta prima di mandarlo. Va impostato prima di begin().
  Serial.setTxBufferSize(1024);
  Serial.begin(USB_BAUD);
  pcLink.begin(Serial, FIRMWARE);
  logger.begin(Serial, pcLink);
  telemetry.begin(Serial, pcLink);
  loadSettings();

  // Una lettura dell'IMU (14 byte) dura ~0.4 ms a 400 kHz invece di ~1.6 ms
  // a 100 kHz: con una lettura ogni ms, a 100 kHz non ci staremmo.
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ);

  receiver.begin(Serial2, CRSF_RX_PIN, CRSF_TX_PIN);

  battery.begin();

  logger.logInfo("%s: in ascolto CRSF su UART2 (RX=%d, TX=%d, %lu baud)",
                 FIRMWARE, CRSF_RX_PIN, CRSF_TX_PIN,
                 (unsigned long)Receiver::BAUD);

  startMotors();

  startImu();
}

void loop() {
  uint32_t now = micros();

  crsfFrames += receiver.update();
  armGuard.update(receiver.getChannel(config.channelMap.arm),
                  receiver.getChannel(config.channelMap.throttle),
                  receiver.hasSignal());

  pcLink.update(now); // comandi dal PC: HELLO, SET_STREAMS, timeout
  applyAlignmentRequest();
  applyDeadbandRequest();
  applyChannelMapRequest();
  battery.update(); // misura davvero solo ogni 100 ms

  // Veloce: sensore e motori, sempre a 1 kHz, collegati o no
  if (imuTimer.isReady(now)) {
    if (imu.read()) {
      imuReads++;
      accel = convertToBody(imu.getAccel(), alignment);
      gyro = convertToBody(imu.getGyro(), alignment);
    } else {
      imuErrors++;
    }

    updateMotors();
  }

  telemetry.sendImu(now, accel, gyro);
  telemetry.sendRc(now, receiver.getChannels(), uint16_t(crsfFramesLastSecond));

  // Lento: statistiche ogni secondo
  if (reportTimer.isReady(now)) {
    crsfFramesLastSecond = crsfFrames;

    telemetry.sendStats({imuReads, imuErrors, crsfFrames, loopMaxUs});
    telemetry.sendBattery(battery.getVoltage(), battery.getPinMilliVolts());

    imuReads = 0;
    imuErrors = 0;
    crsfFrames = 0;
    loopMaxUs = 0;
  }

  uint32_t loopUs = micros() - now;
  if (loopUs > loopMaxUs)
    loopMaxUs = loopUs;
}
