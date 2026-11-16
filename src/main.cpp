#include "HardwareSerial.h"
#include "comms/fc_link.h"
#include "comms/logger.h"
#include "comms/telemetry.h"
#include "config/settings.h"
#include "control/arm_guard.h"
#include "control/mixer.h"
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
#include <Arduino.h>
#include <Wire.h>
#include <cstdint>

constexpr const char *FIRMWARE = "esp32-fc";

// Seriale USB verso il PC (monitor di PlatformIO o interfaccia web).
// 921600 baud: ~92 KB/s, abbastanza anche per l'IMU a Ø kHz (~32 KB/s).
// Deve coincidere con monitor_speed in platformio.ini.
constexpr uint32_t USB_BAUD = 921600;

// I2C a 400 kHz (fast mode), supportato dall'MPU6500.
constexpr uint32_t I2C_FREQ_HZ = 400000;

// Sensore e motori ogni 1 ms → 1000 volte al secondo.
constexpr uint32_t CONTROL_INTERVAL_US = 1000;

// Batteria: partitore 100k (verso la batteria) / 10k (verso massa).
// (R1 + R2) / R2 = (100k + 10k) / 10k. Da sostituire con il valore calibrato:
// tensione vera della batteria (tester) / tensione sul pin.
constexpr float BATTERY_DIVIDER = 11.0f;

Link pcLink(Serial, FIRMWARE);
Logger logger(Serial, pcLink);
Settings settings(pcLink, logger);
Receiver receiver(Serial2, CRSF_RX_PIN, CRSF_TX_PIN);
Mpu6500 mpu(Wire);
Imu imu(mpu, settings, logger);
ArmGuard armGuard(logger, receiver, settings);
Sticks sticks(receiver, settings);
Motors motors(logger);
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

  // Una lettura dell'IMU (14 byte) dura ~0.4 ms a 400 kHz invece di ~1.6 ms
  // a 100 kHz: con una lettura ogni ms, a 100 kHz non ci staremmo.
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ);

  receiver.begin();

  battery.begin();

  logger.logInfo("%s: in ascolto CRSF su UART2 (RX=%d, TX=%d, %lu baud)",
                 FIRMWARE, CRSF_RX_PIN, CRSF_TX_PIN,
                 (unsigned long)Receiver::BAUD);

  motors.begin();

  imu.begin();
}

void loop() {
  uint32_t now = micros();

  stats.countCrsfFrames(receiver.update());
  armGuard.update();

  pcLink.update(now); // comandi dal PC: HELLO, SET_STREAMS, timeout
  settings.update();
  battery.update(); // misura davvero solo ogni 100 ms

  // Veloce: sensore e motori, sempre a 1 kHz, collegati o no
  if (controlTimer.isReady(now)) {
    stats.countImuRead(imu.update());

    // Senza PID gli stick vanno dritti al mixer: solo per il test al banco,
    // senza eliche.
    MotorCommands commands = Mixer::mix(sticks.getThrottle(), sticks.getRoll(),
                                        sticks.getPitch(), sticks.getYaw());
    motors.update(armGuard.isArmed(), commands);
  }

  telemetry.update(now);
  stats.measureLoop(now);
}
