#pragma once
#include <Preferences.h>
#include <cstdint>

#include "comms/fc_link.h"
#include "comms/logger.h"
#include "fc_protocol.h"
#include "mpu6500_math.h"

// Le impostazioni di AlphaFlight: salvate nella flash (NVS), cambiate
// dall'interfaccia web e rimandate a lei con CONFIG.
class Settings {
public:
  Settings(Link &link, Logger &logger) : link(link), logger(logger) {}

  // Legge dalla flash: valori mancanti o rovinati valgono il default.
  void begin();

  // A ogni giro di loop: applica e salva le richieste dell'interfaccia.
  void update();

  const BoardAlignment &getAlignment() const { return alignment; }
  const fcp::ChannelMapMsg &getChannelMap() const { return config.channelMap; }

  // Zona morta attorno al centro degli stick, in valori CRSF.
  uint8_t getDeadband() const { return config.deadband; }
  uint8_t getYawDeadband() const { return config.yawDeadband; }

  // PID e rate di ogni asse.
  const fcp::TuningMsg &getTuning() const { return config.tuning; }

private:
  uint8_t loadAlignment();
  uint8_t loadDeadband(const char *key);
  fcp::ChannelMapMsg loadChannelMap();
  fcp::TuningMsg loadTuning();

  // true se l'interfaccia ha chiesto un cambio, già applicato e salvato.
  bool applyAlignmentRequest();
  bool applyDeadbandRequest();
  bool applyChannelMapRequest();
  bool applyTuningRequest();

  Link &link;
  Logger &logger;
  Preferences preferences;

  // Impostazioni in uso, come le vede l'interfaccia (CONFIG).
  fcp::ConfigMsg config{};

  // Gli assi che derivano da config.alignment.
  BoardAlignment alignment{};
};
