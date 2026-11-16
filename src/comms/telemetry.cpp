#include "telemetry.h"

void Telemetry::begin(Stream &serial, Link &link) {
  this->serial = &serial;
  this->link = &link;
}

void Telemetry::sendImu(uint32_t nowUs, const Vec3 &accel, const Vec3 &gyro) {
  if (link->isConnected()) {
    if (link->shouldSendImu(nowUs))
      link->sendImu(
          {nowUs, accel.x, accel.y, accel.z, gyro.x, gyro.y, gyro.z});
  } else if (imuTextTimer.isReady(nowUs)) {
    serial->printf("Accel [g]: x=%6.2f y=%6.2f z=%6.2f   "
                   "Gyro [dps]: x=%7.1f y=%7.1f z=%7.1f\n",
                   accel.x, accel.y, accel.z, gyro.x, gyro.y, gyro.z);
  }
}

void Telemetry::sendRc(uint32_t nowUs, const uint16_t *channels,
                       uint16_t framesPerSecond) {
  if (link->isConnected()) {
    if (!link->shouldSendRc(nowUs))
      return;

    fcp::RcMsg msg;
    msg.timeUs = nowUs;
    for (int i = 0; i < fcp::CHANNELS; i++)
      msg.channels[i] = channels[i];
    msg.framesPerSecond = framesPerSecond;
    link->sendRc(msg);
  } else if (rcTextTimer.isReady(nowUs)) {
    // Grezzi CRSF: 172-1811, tutti a 0 = nessun frame ricevuto.
    serial->print("CH:");
    for (int i = 0; i < fcp::CHANNELS; i++)
      serial->printf(" %4u", channels[i]);
    serial->println();
  }
}

void Telemetry::sendStats(const Stats &stats) {
  if (link->isConnected()) {
    fcp::StatusMsg msg;
    msg.imuReads = uint16_t(stats.imuReads);
    msg.imuErrors = uint16_t(stats.imuErrors);
    msg.loopMaxUs =
        uint16_t(stats.loopMaxUs > 0xFFFF ? 0xFFFF : stats.loopMaxUs);
    msg.uptimeMs = millis();
    link->sendStatus(msg);
  } else {
    serial->printf("IMU: letture/s=%lu errori/s=%lu   CRSF: frame/s=%lu   "
                   "loop max=%lu us\n",
                   (unsigned long)stats.imuReads,
                   (unsigned long)stats.imuErrors,
                   (unsigned long)stats.crsfFrames,
                   (unsigned long)stats.loopMaxUs);
  }
}

void Telemetry::sendBattery(float voltage, float pinMilliVolts) {
  if (link->isConnected()) {
    fcp::BatteryMsg msg;
    msg.voltageMv = uint16_t(voltage * 1000.0f + 0.5f); // arrotondati
    msg.pinMv = uint16_t(pinMilliVolts + 0.5f);
    link->sendBattery(msg);
  } else {
    serial->printf("Batteria: %.2f V (pin %.0f mV)\n", voltage, pinMilliVolts);
  }
}
