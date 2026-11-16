#pragma once
// Helper condivisi dai test (Unity e doctest): costruiscono frame CRSF validi
// a partire dai valori dei canali, così ogni test parte da pacchetti "veri".
#include <cstdint>
#include <cstring>

#include "crsf_utils.h"

namespace crsf_test {

constexpr uint8_t SYNC = 0xC8;
constexpr uint8_t TYPE_RC = 0x16;         // RC_CHANNELS_PACKED
constexpr uint8_t TYPE_LINK_STATS = 0x14; // LINK_STATISTICS
constexpr int CHANNELS = 16;
constexpr int RC_PAYLOAD_LEN = 22; // 16 canali * 11 bit = 176 bit = 22 byte
constexpr int RC_FRAME_LEN = 26;   // sync + len + type + payload + crc
constexpr uint16_t CH_MIN = 172;
constexpr uint16_t CH_MID = 992;
constexpr uint16_t CH_MAX = 1811;

// Impacchetta 16 valori a 11 bit, LSB first, in 22 byte (formato CRSF).
inline void packChannels(const uint16_t ch[CHANNELS], uint8_t out[RC_PAYLOAD_LEN]) {
  memset(out, 0, RC_PAYLOAD_LEN);
  for (int c = 0; c < CHANNELS; c++) {
    uint32_t v = ch[c] & 0x7FF;
    int base = c * 11;
    for (int b = 0; b < 11; b++)
      if (v & (1u << b))
        out[(base + b) / 8] |= uint8_t(1u << ((base + b) % 8));
  }
}

// Frame generico: [SYNC][len][type][payload...][crc]. Ritorna i byte scritti.
inline int buildFrame(uint8_t type, const uint8_t *payload, int payloadLen, uint8_t *out) {
  out[0] = SYNC;
  out[1] = uint8_t(payloadLen + 2); // type + payload + crc
  out[2] = type;
  memcpy(out + 3, payload, payloadLen);
  out[3 + payloadLen] = crsf::computeCrc8(out + 2, payloadLen + 1);
  return payloadLen + 4;
}

// Frame RC completo (26 byte) con i canali dati.
inline int buildRcFrame(const uint16_t ch[CHANNELS], uint8_t out[RC_FRAME_LEN]) {
  uint8_t payload[RC_PAYLOAD_LEN];
  packChannels(ch, payload);
  return buildFrame(TYPE_RC, payload, RC_PAYLOAD_LEN, out);
}

// Riempie ch[] con valori tutti diversi e dentro il range CRSF.
inline void fillDistinct(uint16_t ch[CHANNELS]) {
  for (int i = 0; i < CHANNELS; i++)
    ch[i] = uint16_t(CH_MIN + i * 100); // 172 ... 1672
}

// Dà in pasto al parser tutti i byte; ritorna quante volte feed() ha
// segnalato un pacchetto completo.
template <class Parser>
inline int feedAll(Parser &p, const uint8_t *data, int len) {
  int decoded = 0;
  for (int i = 0; i < len; i++)
    if (p.feed(data[i]))
      decoded++;
  return decoded;
}

} // namespace crsf_test
