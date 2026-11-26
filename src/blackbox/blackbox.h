#pragma once
#include <cstddef>
#include <cstdint>

#include "blackbox_recorder.h"
#include "comms/fc_link.h"
#include "comms/logger.h"
#include "config/settings.h"
#include "control/pid_controller.h"
#include "interval.h"
#include "motors/motors.h"
#include "radio/receiver.h"
#include "sensors/imu.h"

// La registrazione in volo per i grafici del PID. Armato con l'interruttore
// di registrazione su: un campione per giro di controllo, in RAM. Da
// disarmato l'interfaccia chiede i campioni e Blackbox glieli manda.
//
// Usa la RAM libera all'avvio, meno RESERVE_BYTES per il WiFi: la durata
// esce nel log.
class Blackbox {
public:
  Blackbox(Logger &logger, Link &link, const Receiver &receiver,
           const Settings &settings, const Imu &imu, const PidController &pid,
           const Motors &motors, uint32_t periodUs);

  // Prima di wifiPort.begin(), che si prende la sua parte di RAM.
  void begin();

  // A ogni giro di controllo, dopo motors.update().
  void record(uint32_t nowUs, bool armed);

  // A ogni giro di loop: stato all'interfaccia e, da disarmato, i campioni
  // che chiede.
  void update(uint32_t nowUs, bool armed);

private:
  static constexpr size_t MAX_BLOCKS = 48;
  static constexpr size_t RESERVE_BYTES = 96 * 1024;
  // Sopra = interruttore su; a 3 posizioni quella in mezzo (~1500) è spento.
  static constexpr uint16_t SWITCH_ON = 1700;
  static constexpr int FRAMES_PER_LOOP = 4;
  static constexpr uint32_t STATUS_INTERVAL_US = 1000000;

  fcp::BlackboxSample makeSample(uint32_t nowUs) const;
  void logStop();
  void sendStatus();
  void sendRequested();

  Logger &logger;
  Link &link;
  const Receiver &receiver;
  const Settings &settings;
  const Imu &imu;
  const PidController &pid;
  const Motors &motors;
  uint16_t rateHz;

  uint8_t *blocks[MAX_BLOCKS] = {};
  BlackboxRecorder recorder;

  // Campioni chiesti e non ancora mandati: da next a end (escluso).
  uint16_t next = 0;
  uint16_t end = 0;

  Interval statusTimer{STATUS_INTERVAL_US};
};
