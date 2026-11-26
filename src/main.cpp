#include "HardwareSerial.h"
#include "blackbox/blackbox.h"
#include "comms/fc_link.h"
#include "comms/logger.h"
#include "comms/pc_port.h"
#include "comms/telemetry.h"
#include "comms/wifi_port.h"
#include "config/settings.h"
#include "control/arm_guard.h"
#include "control/mixer.h"
#include "control/pid_controller.h"
#include "debug/loop_stats.h"
#include "esp32-hal.h"
#include "interval.h"
#include "motors/motors.h"
#include "pins.h"
#include "radio/receiver.h"
#include "radio/sticks.h"
#include "sensors/battery_monitor.h"
#include "sensors/imu.h"
#include "sensors/mpu6500.h"
#include "wifi_secrets.h"
#include <Arduino.h>
#include <SPI.h>
#include <cstdint>

constexpr const char *FIRMWARE = "esp32-fc";

// Seriale USB verso il PC (monitor di PlatformIO o interfaccia web).
// 921600 baud: ~92 KB/s, abbastanza anche per l'IMU a 1 kHz (~32 KB/s).
// Deve coincidere con monitor_speed in platformio.ini.
constexpr uint32_t USB_BAUD = 921600;

// I2C a 400 kHz (fast mode), supportato dall'MPU6500.
constexpr uint32_t I2C_FREQ_HZ = 400000;

// Una lettura I2C dura ~0.5 ms: se il sensore non risponde, dopo 5 ms si
// rinuncia (di fabbrica 50 ms, un blocco del controllo). Più corto rischia di
// interrompere a metà letture solo un po' lente.
constexpr uint16_t I2C_TIMEOUT_MS = 5;

// Sensore e motori ogni 1 ms → 1000 volte al secondo.
constexpr uint32_t CONTROL_INTERVAL_US = 1000;

// Batteria: partitore 100k (verso la batteria) / 10k (verso massa).
// (R1 + R2) / R2 = (100k + 10k) / 10k. Da sostituire con il valore calibrato:
// tensione vera della batteria (tester) / tensione sul pin.
constexpr float BATTERY_DIVIDER = 11.0f;

// WifiPort scrive nel log, e il log passa dal Link che usa WifiPort: logger
// si dichiara qui e si crea due righe più sotto.
extern Logger logger;
WifiPort wifiPort(logger, WIFI_SSID, WIFI_PASSWORD);
PcPort pcPort(Serial, wifiPort);
Link pcLink(pcPort, FIRMWARE);
Logger logger(Serial, pcLink);
Settings settings(pcLink, logger);
Receiver receiver(Serial2, CRSF_RX_PIN, CRSF_TX_PIN);

Mpu6500 mpu(SPI, SPI_CS_PIN);
Imu imu(mpu, settings, pcLink, logger);
ArmGuard armGuard(logger, receiver, settings, imu);
Sticks sticks(receiver, settings);
PidController pid(sticks, imu, settings, CONTROL_INTERVAL_US);
Motors motors(logger, pcLink);
Blackbox blackbox(logger, pcLink, receiver, settings, imu, pid, motors,
                  CONTROL_INTERVAL_US);
BatteryMonitor battery(BATTERY_PIN, BATTERY_DIVIDER);
LoopStats stats;
Telemetry telemetry(Serial, pcLink, imu, receiver, battery, stats);

Interval controlTimer(CONTROL_INTERVAL_US);

void setup() {
  // Senza buffer la Serial ha solo la FIFO hardware da 128 byte: una stampa
  // più lunga fa aspettare il loop finché i byte non sono partiti. Con 1024
  // byte printf copia nel buffer e torna subito, e Link può controllare se un
  // frame ci sta prima di mandarlo. Va impostato prima di begin().
  Serial.setTxBufferSize(1024);
  Serial.begin(USB_BAUD);
  settings.begin();

  SPI.begin(SPI_SCK_PIN, SPI_MISO_PIN, SPI_MOSI_PIN, SPI_CS_PIN);

  receiver.begin();

  battery.begin();

  logger.logInfo("%s: in ascolto CRSF su UART2 (RX=%d, TX=%d, %lu baud)",
                 FIRMWARE, CRSF_RX_PIN, CRSF_TX_PIN,
                 (unsigned long)Receiver::BAUD);

  motors.begin();

  imu.begin();

  blackbox.begin(); // prima del WiFi: la RAM che resta è sua

  wifiPort.begin();
}

void loop() {
  uint32_t now = micros();

  stats.countCrsfFrames(receiver.update());
  armGuard.update();

  pcLink.update(now); // comandi dal PC: HELLO, SET_STREAMS, timeout
  settings.update();
  battery.update(); // una lettura ogni 6 ms, la media ogni ~100 ms

  // Veloce: sensore e motori, sempre a 1 kHz, collegati o no
  if (controlTimer.isReady(now)) {
    bool armed = armGuard.isArmed();
    stats.countImuRead(imu.update(armed));

    Vec3 correction = pid.update(armed, now);
    MotorCommands commands = Mixer::mix(sticks.getThrottle(), correction.x,
                                        correction.y, correction.z);
    motors.update(armed, commands);
    blackbox.record(now, armed);
  }

  telemetry.update(now, armGuard.isArmed());
  blackbox.update(now, armGuard.isArmed());
  wifiPort.update(now, armGuard.isArmed()); // spento da armato
  stats.measureLoop(now);
}
