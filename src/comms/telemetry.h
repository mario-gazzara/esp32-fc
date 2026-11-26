#pragma once
#include <Arduino.h>

#include "debug/loop_stats.h"
#include "fc_link.h"
#include "interval.h"
#include "radio/receiver.h"
#include "sensors/battery_monitor.h"
#include "sensors/imu.h"

// Dati del drone: frame binari se l'interfaccia è collegata (alle frequenze
// che chiede lei), altrimenti testo sulla Serial.
class Telemetry {
public:
  Telemetry(Stream &serial, Link &link, const Imu &imu,
            const Receiver &receiver, const BatteryMonitor &battery,
            LoopStats &stats)
      : serial(serial), link(link), imu(imu), receiver(receiver),
        battery(battery), stats(stats) {}

  // A ogni giro di loop: manda solo quello per cui è ora. Da armato niente
  // testo, tranne la riga delle statistiche: una printf con i float dura fino
  // a 1 ms e fa saltare un giro del controllo.
  void update(uint32_t nowUs, bool armed);

private:
  static constexpr uint32_t TEXT_INTERVAL_US = 100000;    // testo ogni 100 ms
  static constexpr uint32_t REPORT_INTERVAL_US = 1000000; // report ogni 1 s

  void sendImu(uint32_t nowUs, bool armed);
  void sendRc(uint32_t nowUs, bool armed);
  void sendStats(const LoopStats::Counts &counts);
  void sendBattery(bool armed);

  Stream &serial;
  Link &link;
  const Imu &imu;
  const Receiver &receiver;
  const BatteryMonitor &battery;
  LoopStats &stats;

  Interval imuTextTimer{TEXT_INTERVAL_US};
  Interval rcTextTimer{TEXT_INTERVAL_US};
  Interval reportTimer{REPORT_INTERVAL_US};

  // Frame RC del secondo appena concluso: resta fermo fino al report dopo.
  uint16_t crsfFramesLastSecond = 0;
};
