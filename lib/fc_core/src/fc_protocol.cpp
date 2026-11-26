#include "fc_protocol.h"

#include <cmath>
#include <cstring>

namespace fcp {

namespace {

// Posizioni dentro il frame: [SYNC][LEN][TYPE][PAYLOAD...][CRC]
constexpr size_t LEN_INDEX = 1;
constexpr size_t PAYLOAD_INDEX = 3;

// Lunghezze fisse dei payload. Il backend controlla le stesse.
constexpr size_t HELLO_LEN = 1;
constexpr size_t SET_STREAMS_LEN = 4;
constexpr size_t IMU_LEN = 4 + 6 * 4;           // 28
constexpr size_t RC_LEN = 4 + CHANNELS * 2 + 2; // 38
constexpr size_t STATUS_LEN = 3 * 2 + 4;        // 10
constexpr size_t SET_ALIGNMENT_LEN = 1;
constexpr size_t SET_DEADBAND_LEN = 2;
constexpr size_t SET_CHANNEL_MAP_LEN = 6;
constexpr size_t SET_MOTOR_DIRECTION_LEN = 2;
constexpr size_t AXIS_TUNING_LEN = 3 * 4 + 2;
constexpr size_t SET_TUNING_LEN = 3 * AXIS_TUNING_LEN; // 42
constexpr size_t CONFIG_LEN = 3 + SET_CHANNEL_MAP_LEN + SET_TUNING_LEN;
constexpr size_t BATTERY_LEN = 2 * 2;
constexpr size_t BLACKBOX_STATUS_LEN = 4 * 2 + 1;
constexpr size_t BLACKBOX_READ_LEN = 3 * 2;
constexpr size_t CALIBRATE_GYRO_LEN = 0;
constexpr size_t BLACKBOX_DATA_HEADER_LEN = 2 + 2 + 1;

// Little-endian: prima il byte meno significativo. Lo scriviamo a mano invece
// di copiare la struct con memcpy, così il risultato non dipende dal
// compilatore (padding tra i campi) né dal processore.
void putU16(uint8_t *ptr, uint16_t v) {
  ptr[0] = uint8_t(v);
  ptr[1] = uint8_t(v >> 8);
}

// Stesso ordine in SET_CHANNEL_MAP e in CONFIG: roll, pitch, gas, yaw, arm,
// registrazione.
void putChannelMap(uint8_t *ptr, const ChannelMapMsg &map) {
  ptr[0] = map.roll;
  ptr[1] = map.pitch;
  ptr[2] = map.throttle;
  ptr[3] = map.yaw;
  ptr[4] = map.arm;
  ptr[5] = map.record;
}

void putU32(uint8_t *ptr, uint32_t v) {
  ptr[0] = uint8_t(v);
  ptr[1] = uint8_t(v >> 8);
  ptr[2] = uint8_t(v >> 16);
  ptr[3] = uint8_t(v >> 24);
}

// Un float sono 4 byte IEEE 754: li leggiamo come intero (memcpy è il modo
// corretto in C++ per reinterpretare i bit) e li scriviamo come un uint32.
void putF32(uint8_t *ptr, float v) {
  uint32_t bits;
  memcpy(&bits, &v, sizeof(bits));
  putU32(ptr, bits);
}

// Stesso ordine in SET_TUNING e in CONFIG: roll, pitch, yaw, ognuno P, I, D e
// rate.
void putTuning(uint8_t *ptr, const TuningMsg &tuning) {
  const AxisTuningMsg axes[] = {tuning.roll, tuning.pitch, tuning.yaw};

  for (const AxisTuningMsg &axis : axes) {
    putF32(ptr + 0, axis.p);
    putF32(ptr + 4, axis.i);
    putF32(ptr + 8, axis.d);
    putU16(ptr + 12, axis.rate);
    ptr += AXIS_TUNING_LEN;
  }
}

// Da valore fisico a intero: value × scale arrotondato, tenuto nei limiti del
// tipo. Un NaN finisce al minimo.
int16_t toFixed(float value, float scale) {
  float scaled = roundf(value * scale);
  if (scaled >= 32767.0f)
    return 32767;
  if (!(scaled > -32768.0f))
    return -32768;
  return int16_t(scaled);
}

uint16_t toFixedUnsigned(float value, float scale) {
  float scaled = roundf(value * scale);
  if (scaled >= 65535.0f)
    return 65535;
  if (!(scaled > 0.0f))
    return 0;
  return uint16_t(scaled);
}

void putI16(uint8_t *ptr, int16_t v) { putU16(ptr, uint16_t(v)); }

uint16_t getU16(const uint8_t *ptr) { return uint16_t(ptr[0] | (ptr[1] << 8)); }

uint32_t getU32(const uint8_t *ptr) {
  return uint32_t(ptr[0]) | uint32_t(ptr[1]) << 8 | uint32_t(ptr[2]) << 16 |
         uint32_t(ptr[3]) << 24;
}

float getF32(const uint8_t *ptr) {
  uint32_t bits = getU32(ptr);
  float v;
  memcpy(&v, &bits, sizeof(v));
  return v;
}

AxisTuningMsg getAxisTuning(const uint8_t *ptr) {
  return {getF32(ptr), getF32(ptr + 4), getF32(ptr + 8), getU16(ptr + 12)};
}

// Il confronto con un NaN è sempre falso: un NaN non passa.
bool inRange(float value, float max) { return value >= 0.0f && value <= max; }

// Aggiunge un byte al CRC: serve al parser, che riceve un byte alla volta.
uint8_t updateCrc8(uint8_t crc, uint8_t byte) {
  crc ^= byte;
  for (int bit = 0; bit < 8; bit++)
    crc = (crc & 0x80) ? uint8_t((crc << 1) ^ 0xD5) : uint8_t(crc << 1);
  return crc;
}

// Scrive sync, LEN, TYPE e CRC attorno a un payload già messo in
// out[PAYLOAD_INDEX...]. Restituisce la lunghezza totale del frame.
size_t finishFrame(Type type, size_t length, uint8_t *out) {
  out[0] = SYNC;
  out[LEN_INDEX] = uint8_t(length);
  out[2] = type;
  // CRC su LEN + TYPE + payload: length + 2 byte a partire da LEN.
  out[PAYLOAD_INDEX + length] = computeCrc8(out + LEN_INDEX, length + 2);
  return length + OVERHEAD;
}

// Quanti byte di "text" stanno in maxBytes senza tagliare un carattere UTF-8
// a metà. In UTF-8 i byte di continuazione sono 10xxxxxx: se il primo byte
// escluso è uno di questi, il carattere è a cavallo del taglio e lo togliamo.
size_t fitUtf8(const char *text, size_t maxBytes) {
  if (text == nullptr)
    return 0;

  size_t length = strlen(text);
  if (length <= maxBytes)
    return length;

  size_t cut = maxBytes;
  while (cut > 0 && (uint8_t(text[cut]) & 0xC0) == 0x80)
    cut--;
  return cut;
}

// INFO e LOG: un byte (versione o livello) seguito dal testo.
size_t encodeByteAndText(Type type, uint8_t first, const char *text,
                         uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  size_t textLength = fitUtf8(text, MAX_PAYLOAD - 1);

  payload[0] = first;
  memcpy(payload + 1, text, textLength);
  return finishFrame(type, 1 + textLength, out);
}

} // namespace

uint8_t computeCrc8(const uint8_t *data, size_t length) {
  uint8_t crc = 0;
  for (size_t i = 0; i < length; i++)
    crc = updateCrc8(crc, data[i]);
  return crc;
}

// ---------- codifica ----------

size_t encodeHello(uint8_t version, uint8_t *out) {
  out[PAYLOAD_INDEX] = version;
  return finishFrame(HELLO, HELLO_LEN, out);
}

size_t encodeSetStreams(const SetStreamsMsg &msg, uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  putU16(payload + 0, msg.imuHz);
  putU16(payload + 2, msg.rcHz);
  return finishFrame(SET_STREAMS, SET_STREAMS_LEN, out);
}

size_t encodeSetAlignment(uint8_t alignment, uint8_t *out) {
  out[PAYLOAD_INDEX] = alignment;
  return finishFrame(SET_ALIGNMENT, SET_ALIGNMENT_LEN, out);
}

size_t encodeSetDeadband(const DeadbandMsg &msg, uint8_t *out) {
  out[PAYLOAD_INDEX + 0] = msg.deadband;
  out[PAYLOAD_INDEX + 1] = msg.yawDeadband;
  return finishFrame(SET_DEADBAND, SET_DEADBAND_LEN, out);
}

size_t encodeSetChannelMap(const ChannelMapMsg &msg, uint8_t *out) {
  putChannelMap(out + PAYLOAD_INDEX, msg);
  return finishFrame(SET_CHANNEL_MAP, SET_CHANNEL_MAP_LEN, out);
}

size_t encodeSetMotorDirection(const MotorDirectionMsg &msg, uint8_t *out) {
  out[PAYLOAD_INDEX + 0] = msg.motor;
  out[PAYLOAD_INDEX + 1] = msg.reversed;
  return finishFrame(SET_MOTOR_DIRECTION, SET_MOTOR_DIRECTION_LEN, out);
}

size_t encodeSetTuning(const TuningMsg &msg, uint8_t *out) {
  putTuning(out + PAYLOAD_INDEX, msg);
  return finishFrame(SET_TUNING, SET_TUNING_LEN, out);
}

size_t encodeCalibrateGyro(uint8_t *out) {
  return finishFrame(CALIBRATE_GYRO, CALIBRATE_GYRO_LEN, out);
}

size_t encodeConfig(const ConfigMsg &msg, uint8_t *out) {
  out[PAYLOAD_INDEX + 0] = msg.alignment;
  out[PAYLOAD_INDEX + 1] = msg.deadband;
  out[PAYLOAD_INDEX + 2] = msg.yawDeadband;
  putChannelMap(out + PAYLOAD_INDEX + 3, msg.channelMap);
  putTuning(out + PAYLOAD_INDEX + 3 + SET_CHANNEL_MAP_LEN, msg.tuning);
  return finishFrame(CONFIG, CONFIG_LEN, out);
}

size_t encodeImu(const ImuMsg &msg, uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  putU32(payload + 0, msg.timeUs);
  putF32(payload + 4, msg.ax);
  putF32(payload + 8, msg.ay);
  putF32(payload + 12, msg.az);
  putF32(payload + 16, msg.gx);
  putF32(payload + 20, msg.gy);
  putF32(payload + 24, msg.gz);
  return finishFrame(IMU, IMU_LEN, out);
}

size_t encodeRc(const RcMsg &msg, uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  putU32(payload, msg.timeUs);
  for (int i = 0; i < CHANNELS; i++)
    putU16(payload + 4 + i * 2, msg.channels[i]);
  putU16(payload + 4 + CHANNELS * 2, msg.framesPerSecond);
  return finishFrame(RC, RC_LEN, out);
}

size_t encodeStatus(const StatusMsg &msg, uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  putU16(payload + 0, msg.imuReads);
  putU16(payload + 2, msg.imuErrors);
  putU16(payload + 4, msg.loopMaxUs);
  putU32(payload + 6, msg.uptimeMs);
  return finishFrame(STATUS, STATUS_LEN, out);
}

size_t encodeBattery(const BatteryMsg &msg, uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  putU16(payload + 0, msg.voltageMv);
  putU16(payload + 2, msg.pinMv);
  return finishFrame(BATTERY, BATTERY_LEN, out);
}

size_t encodeBlackboxStatus(const BlackboxStatusMsg &msg, uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  putU16(payload + 0, msg.id);
  putU16(payload + 2, msg.samples);
  putU16(payload + 4, msg.capacity);
  putU16(payload + 6, msg.rateHz);
  payload[8] = msg.recording;
  return finishFrame(BLACKBOX_STATUS, BLACKBOX_STATUS_LEN, out);
}

size_t encodeBlackboxRead(const BlackboxReadMsg &msg, uint8_t *out) {
  uint8_t *payload = out + PAYLOAD_INDEX;
  putU16(payload + 0, msg.id);
  putU16(payload + 2, msg.first);
  putU16(payload + 4, msg.count);
  return finishFrame(BLACKBOX_READ, BLACKBOX_READ_LEN, out);
}

// Tempo, poi per roll, pitch e yaw setpoint, gyro, P, I e D, poi i motori.
void encodeBlackboxSample(const BlackboxSample &sample, uint8_t *out) {
  putU32(out, sample.timeUs);
  uint8_t *ptr = out + 4;

  const BlackboxAxis *axes[] = {&sample.roll, &sample.pitch, &sample.yaw};

  for (const BlackboxAxis *axis : axes) {
    putI16(ptr + 0, toFixed(axis->setpoint, BLACKBOX_RATE_SCALE));
    putI16(ptr + 2, toFixed(axis->gyro, BLACKBOX_RATE_SCALE));
    putI16(ptr + 4, toFixed(axis->p, BLACKBOX_TERM_SCALE));
    putI16(ptr + 6, toFixed(axis->i, BLACKBOX_TERM_SCALE));
    putI16(ptr + 8, toFixed(axis->d, BLACKBOX_TERM_SCALE));
    ptr += 10;
  }

  for (float motor : sample.motors) {
    putU16(ptr, toFixedUnsigned(motor, BLACKBOX_TERM_SCALE));
    ptr += 2;
  }
}

size_t encodeBlackboxData(uint16_t id, uint16_t first,
                          const uint8_t *const *samples, uint8_t count,
                          uint8_t *out) {
  if (count > BLACKBOX_SAMPLES_PER_FRAME)
    count = BLACKBOX_SAMPLES_PER_FRAME;

  uint8_t *payload = out + PAYLOAD_INDEX;
  putU16(payload + 0, id);
  putU16(payload + 2, first);
  payload[4] = count;

  uint8_t *ptr = payload + BLACKBOX_DATA_HEADER_LEN;
  for (uint8_t s = 0; s < count; s++)
    memcpy(ptr + s * BLACKBOX_SAMPLE_LEN, samples[s], BLACKBOX_SAMPLE_LEN);

  return finishFrame(BLACKBOX_DATA,
                     BLACKBOX_DATA_HEADER_LEN + count * BLACKBOX_SAMPLE_LEN,
                     out);
}

size_t encodeInfo(uint8_t version, const char *firmware, uint8_t *out) {
  return encodeByteAndText(INFO, version, firmware, out);
}

size_t encodeLog(LogLevel level, const char *text, uint8_t *out) {
  return encodeByteAndText(LOG, uint8_t(level), text, out);
}

// ---------- parser ----------

bool FrameParser::feed(uint8_t byte) {
  switch (state) {
  case WAIT_SYNC:
    // Tutto quello che non è un sync (testo, rumore) viene ignorato.
    if (byte == SYNC)
      state = READ_LEN;
    return false;

  case READ_LEN:
    frameLength = byte;
    crc = updateCrc8(0, byte);
    state = READ_TYPE;
    return false;

  case READ_TYPE:
    frameType = byte;
    crc = updateCrc8(crc, byte);
    received = 0;
    state = frameLength > 0 ? READ_PAYLOAD : READ_CRC;
    return false;

  case READ_PAYLOAD:
    buffer[received++] = byte;
    crc = updateCrc8(crc, byte);
    if (received == frameLength)
      state = READ_CRC;
    return false;

  case READ_CRC:
    // Valido o no, il frame è finito: il prossimo byte deve essere un sync.
    state = WAIT_SYNC;
    return byte == crc;
  }

  return false;
}

// ---------- decodifica dei comandi ----------

bool decodeHello(const uint8_t *payload, size_t length, uint8_t &version) {
  if (length != HELLO_LEN)
    return false;
  version = payload[0];
  return true;
}

bool decodeSetStreams(const uint8_t *payload, size_t length,
                      SetStreamsMsg &msg) {
  if (length != SET_STREAMS_LEN)
    return false;
  msg.imuHz = getU16(payload + 0);
  msg.rcHz = getU16(payload + 2);
  return true;
}

bool decodeSetAlignment(const uint8_t *payload, size_t length,
                        uint8_t &alignment) {
  if (length != SET_ALIGNMENT_LEN)
    return false;
  alignment = payload[0];
  return true;
}

bool decodeSetDeadband(const uint8_t *payload, size_t length,
                       DeadbandMsg &msg) {
  if (length != SET_DEADBAND_LEN)
    return false;
  msg.deadband = payload[0];
  msg.yawDeadband = payload[1];
  return true;
}

bool decodeSetChannelMap(const uint8_t *payload, size_t length,
                         ChannelMapMsg &msg) {
  if (length != SET_CHANNEL_MAP_LEN)
    return false;
  msg.roll = payload[0];
  msg.pitch = payload[1];
  msg.throttle = payload[2];
  msg.yaw = payload[3];
  msg.arm = payload[4];
  msg.record = payload[5];
  return true;
}

bool decodeSetMotorDirection(const uint8_t *payload, size_t length,
                             MotorDirectionMsg &msg) {
  if (length != SET_MOTOR_DIRECTION_LEN)
    return false;
  msg.motor = payload[0];
  msg.reversed = payload[1];
  return true;
}

bool decodeSetTuning(const uint8_t *payload, size_t length, TuningMsg &msg) {
  if (length != SET_TUNING_LEN)
    return false;
  msg.roll = getAxisTuning(payload);
  msg.pitch = getAxisTuning(payload + AXIS_TUNING_LEN);
  msg.yaw = getAxisTuning(payload + 2 * AXIS_TUNING_LEN);
  return true;
}

bool decodeBlackboxRead(const uint8_t *payload, size_t length,
                        BlackboxReadMsg &msg) {
  if (length != BLACKBOX_READ_LEN)
    return false;
  msg.id = getU16(payload + 0);
  msg.first = getU16(payload + 2);
  msg.count = getU16(payload + 4);
  return true;
}

bool decodeCalibrateGyro(const uint8_t *, size_t length) {
  return length == CALIBRATE_GYRO_LEN;
}

bool isValidChannelMap(const ChannelMapMsg &msg) {
  const uint8_t channels[] = {msg.roll, msg.pitch, msg.throttle,
                              msg.yaw,  msg.arm,   msg.record};
  constexpr size_t count = sizeof(channels);

  for (size_t i = 0; i < count; i++) {
    if (channels[i] >= CHANNELS)
      return false;
    for (size_t j = i + 1; j < count; j++) {
      if (channels[i] == channels[j])
        return false;
    }
  }
  return true;
}

bool isValidTuning(const TuningMsg &msg) {
  const AxisTuningMsg axes[] = {msg.roll, msg.pitch, msg.yaw};

  for (const AxisTuningMsg &axis : axes) {
    if (!inRange(axis.p, MAX_P) || !inRange(axis.i, MAX_I) ||
        !inRange(axis.d, MAX_D) || axis.rate > MAX_RATE)
      return false;
  }
  return true;
}

} // namespace fcp
