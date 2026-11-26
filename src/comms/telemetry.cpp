#include "telemetry.h"

using namespace fcp;

void Telemetry::update(uint32_t nowUs, bool armed) {
  sendImu(nowUs, armed);
  sendRc(nowUs, armed);

  if (reportTimer.isReady(nowUs)) {
    LoopStats::Counts counts = stats.takeCounts();
    crsfFramesLastSecond = uint16_t(counts.crsfFrames);

    sendStats(counts);
    sendBattery(armed);
  }
}

void Telemetry::sendImu(uint32_t nowUs, bool armed) {
  const Vec3 &accel = imu.getAccel();
  const Vec3 &gyro = imu.getGyro();

  if (link.isConnected()) {
    if (link.shouldSendImu(nowUs))
      link.sendImu(
          {nowUs, accel.x, accel.y, accel.z, gyro.x, gyro.y, gyro.z});
  } else if (!armed && imuTextTimer.isReady(nowUs)) {
    serial.printf("Accel [g]: x=%6.2f y=%6.2f z=%6.2f   "
                  "Gyro [dps]: x=%7.1f y=%7.1f z=%7.1f\n",
                  accel.x, accel.y, accel.z, gyro.x, gyro.y, gyro.z);
  }
}

void Telemetry::sendRc(uint32_t nowUs, bool armed) {
  const uint16_t *channels = receiver.getChannels();

  if (link.isConnected()) {
    if (!link.shouldSendRc(nowUs))
      return;

    RcMsg msg;
    msg.timeUs = nowUs;
    for (int i = 0; i < CHANNELS; i++)
      msg.channels[i] = channels[i];
    msg.framesPerSecond = crsfFramesLastSecond;
    link.sendRc(msg);
  } else if (!armed && rcTextTimer.isReady(nowUs)) {
    // Grezzi CRSF: 172-1811, tutti a 0 = nessun frame ricevuto.
    serial.print("CH:");
    for (int i = 0; i < CHANNELS; i++)
      serial.printf(" %4u", channels[i]);
    serial.println();
  }
}

void Telemetry::sendStats(const LoopStats::Counts &counts) {
  if (link.isConnected()) {
    StatusMsg msg;
    msg.imuReads = uint16_t(counts.imuReads);
    msg.imuErrors = uint16_t(counts.imuErrors);
    msg.loopMaxUs =
        uint16_t(counts.loopMaxUs > 0xFFFF ? 0xFFFF : counts.loopMaxUs);
    msg.uptimeMs = millis();
    link.sendStatus(msg);
  } else {
    serial.printf("IMU: letture/s=%lu errori/s=%lu   CRSF: frame/s=%lu   "
                  "loop max=%lu us\n",
                  (unsigned long)counts.imuReads,
                  (unsigned long)counts.imuErrors,
                  (unsigned long)counts.crsfFrames,
                  (unsigned long)counts.loopMaxUs);
  }
}

void Telemetry::sendBattery(bool armed) {
  float voltage = battery.getVoltage();
  float pinMilliVolts = battery.getPinMilliVolts();

  if (link.isConnected()) {
    BatteryMsg msg;
    msg.voltageMv = uint16_t(voltage * 1000.0f + 0.5f); // arrotondati
    msg.pinMv = uint16_t(pinMilliVolts + 0.5f);
    link.sendBattery(msg);
  } else if (!armed) {
    serial.printf("Batteria: %.2f V (pin %.0f mV)\n", voltage, pinMilliVolts);
  }
}
