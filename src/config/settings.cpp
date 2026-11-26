#include "settings.h"

using namespace fcp;

namespace {

// Impostazioni salvate nella flash (NVS): restano anche da spento.
constexpr const char *SETTINGS_NAMESPACE = "alphaflight";
constexpr const char *ALIGNMENT_KEY = "align";
constexpr const char *DEADBAND_KEY = "deadband";
constexpr const char *YAW_DEADBAND_KEY = "yaw_deadband";
constexpr const char *CHANNEL_MAP_KEY = "channel_map";
constexpr const char *TUNING_KEY = "tuning";

// Come è montato l'MPU6500 (vedi getBoardAlignment): si sceglie
// dall'interfaccia web, pagina Assetto. Finché non lo si imposta vale 0,
// freccia X del chip verso il muso e faccia in su.
constexpr uint8_t DEFAULT_ALIGNMENT = 0;

// Zona morta degli stick (pagina Ricevente): 0 come in Betaflight.
constexpr uint8_t DEFAULT_DEADBAND = 0;

// Canali della radio (pagina Ricevente), da 0: ordine AETR, armamento su
// CH5 (AUX1) e registrazione su CH6 (AUX2).
constexpr ChannelMapMsg DEFAULT_CHANNEL_MAP{0, 1, 2, 3, 4, 5};

// PID e rate (pagina PID): i PID di partenza di Betaflight (45/80/30) portati
// in millesimi di motore, rate bassi per imparare.
constexpr TuningMsg DEFAULT_TUNING{{1.44f, 19.6f, 0.0159f, 200},
                                   {1.51f, 20.5f, 0.018f, 200},
                                   {1.44f, 19.6f, 0.0f, 200}};

} // namespace

void Settings::begin() {
  preferences.begin(SETTINGS_NAMESPACE, false);

  config.alignment = loadAlignment();
  config.deadband = loadDeadband(DEADBAND_KEY);
  config.yawDeadband = loadDeadband(YAW_DEADBAND_KEY);
  config.channelMap = loadChannelMap();
  config.tuning = loadTuning();
  alignment = getBoardAlignment(config.alignment);

  link.setConfig(config);
}

void Settings::update() {
  // |= e non ||: le richieste vanno guardate tutte, anche dopo un cambio.
  bool changed = false;
  changed |= applyAlignmentRequest();
  changed |= applyDeadbandRequest();
  changed |= applyChannelMapRequest();
  changed |= applyTuningRequest();

  if (changed)
    link.setConfig(config);
}

// Un valore fuori scala vale come non impostato.
uint8_t Settings::loadAlignment() {
  uint8_t code = preferences.getUChar(ALIGNMENT_KEY, DEFAULT_ALIGNMENT);
  return code < ALIGNMENT_COUNT ? code : DEFAULT_ALIGNMENT;
}

uint8_t Settings::loadDeadband(const char *key) {
  uint8_t value = preferences.getUChar(key, DEFAULT_DEADBAND);
  return value > MAX_DEADBAND ? DEFAULT_DEADBAND : value;
}

ChannelMapMsg Settings::loadChannelMap() {
  ChannelMapMsg channelMap;
  size_t read = preferences.getBytes(CHANNEL_MAP_KEY, &channelMap,
                                     sizeof(channelMap));

  if (read != sizeof(channelMap) || !isValidChannelMap(channelMap))
    return DEFAULT_CHANNEL_MAP;
  return channelMap;
}

TuningMsg Settings::loadTuning() {
  TuningMsg tuning;
  size_t read = preferences.getBytes(TUNING_KEY, &tuning, sizeof(tuning));

  if (read != sizeof(tuning) || !isValidTuning(tuning))
    return DEFAULT_TUNING;
  return tuning;
}

bool Settings::applyAlignmentRequest() {
  uint8_t code;

  if (!link.takeAlignmentRequest(code))
    return false;

  // putUChar scrive in flash solo se il valore è cambiato.
  preferences.putUChar(ALIGNMENT_KEY, code);
  config.alignment = code;
  alignment = getBoardAlignment(code);

  logger.logInfo("Allineamento IMU impostato a %u", unsigned(code));
  return true;
}

bool Settings::applyDeadbandRequest() {
  DeadbandMsg deadband;

  if (!link.takeDeadbandRequest(deadband))
    return false;

  preferences.putUChar(DEADBAND_KEY, deadband.deadband);
  preferences.putUChar(YAW_DEADBAND_KEY, deadband.yawDeadband);
  config.deadband = deadband.deadband;
  config.yawDeadband = deadband.yawDeadband;

  logger.logInfo("Zona morta impostata: roll/pitch %u, yaw %u",
                 unsigned(deadband.deadband), unsigned(deadband.yawDeadband));
  return true;
}

bool Settings::applyChannelMapRequest() {
  ChannelMapMsg channelMap;

  if (!link.takeChannelMapRequest(channelMap))
    return false;

  preferences.putBytes(CHANNEL_MAP_KEY, &channelMap, sizeof(channelMap));
  config.channelMap = channelMap;

  // +1: nell'interfaccia e sulla radio i canali partono da CH1.
  logger.logInfo("Canali: roll CH%u, pitch CH%u, gas CH%u, yaw CH%u, arm CH%u, "
                 "registrazione CH%u",
                 channelMap.roll + 1u, channelMap.pitch + 1u,
                 channelMap.throttle + 1u, channelMap.yaw + 1u,
                 channelMap.arm + 1u, channelMap.record + 1u);
  return true;
}

bool Settings::applyTuningRequest() {
  TuningMsg tuning;

  if (!link.takeTuningRequest(tuning))
    return false;

  preferences.putBytes(TUNING_KEY, &tuning, sizeof(tuning));
  config.tuning = tuning;

  const AxisTuningMsg &roll = tuning.roll;
  const AxisTuningMsg &pitch = tuning.pitch;
  const AxisTuningMsg &yaw = tuning.yaw;
  logger.logInfo("PID (P/I/D): roll %g/%g/%g, pitch %g/%g/%g, yaw %g/%g/%g; "
                 "rate %u, %u, %u °/s",
                 double(roll.p), double(roll.i), double(roll.d),
                 double(pitch.p), double(pitch.i), double(pitch.d),
                 double(yaw.p), double(yaw.i), double(yaw.d),
                 unsigned(roll.rate), unsigned(pitch.rate),
                 unsigned(yaw.rate));
  return true;
}
