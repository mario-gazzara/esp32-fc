#include "fc_protocol.h"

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
constexpr size_t SET_CHANNEL_MAP_LEN = 5;
constexpr size_t CONFIG_LEN = 3 + SET_CHANNEL_MAP_LEN;
constexpr size_t BATTERY_LEN = 2 * 2;

// Little-endian: prima il byte meno significativo. Lo scriviamo a mano invece
// di copiare la struct con memcpy, così il risultato non dipende dal
// compilatore (padding tra i campi) né dal processore.
void putU16(uint8_t *ptr, uint16_t v) {
  ptr[0] = uint8_t(v);
  ptr[1] = uint8_t(v >> 8);
}

// Stesso ordine in SET_CHANNEL_MAP e in CONFIG: roll, pitch, gas, yaw, arm.
void putChannelMap(uint8_t *ptr, const ChannelMapMsg &map) {
  ptr[0] = map.roll;
  ptr[1] = map.pitch;
  ptr[2] = map.throttle;
  ptr[3] = map.yaw;
  ptr[4] = map.arm;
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

uint16_t getU16(const uint8_t *ptr) { return uint16_t(ptr[0] | (ptr[1] << 8)); }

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

size_t encodeConfig(const ConfigMsg &msg, uint8_t *out) {
  out[PAYLOAD_INDEX + 0] = msg.alignment;
  out[PAYLOAD_INDEX + 1] = msg.deadband;
  out[PAYLOAD_INDEX + 2] = msg.yawDeadband;
  putChannelMap(out + PAYLOAD_INDEX + 3, msg.channelMap);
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
  return true;
}

bool isValidChannelMap(const ChannelMapMsg &msg) {
  const uint8_t channels[] = {msg.roll, msg.pitch, msg.throttle, msg.yaw,
                              msg.arm};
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

} // namespace fcp
