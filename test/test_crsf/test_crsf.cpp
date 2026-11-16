// Test Unity della libreria crsf_parser.
// Gira sia in locale (pio test -e native) sia sulla scheda (pio test -e
// esp32dev).
#include <unity.h>

#include "../common/crsf_test_packets.h"
#include "crsf_parser.h"
#include "crsf_utils.h"

using namespace crsf_test;

void setUp() {}
void tearDown() {}

// ---------- crc8 ----------

void test_crc8_empty_is_zero() {
  TEST_ASSERT_EQUAL_HEX8(0x00, crsf::computeCrc8(nullptr, 0));
}

void test_crc8_dvb_s2_check_value() {
  // CRC-8/DVB-S2 (poly 0xD5, init 0): il vettore standard "123456789" dà 0xBC.
  const uint8_t msg[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX8(0xBC, crsf::computeCrc8(msg, sizeof(msg)));
}

void test_crc8_detects_single_bit_flip() {
  uint8_t msg[] = {0x16, 0xE0, 0x03, 0x1F, 0x58};
  uint8_t before = crsf::computeCrc8(msg, sizeof(msg));
  msg[2] ^= 0x01;
  TEST_ASSERT_NOT_EQUAL(before, crsf::computeCrc8(msg, sizeof(msg)));
}

// ---------- readChannel ----------

void test_readChannel_roundtrip_all_channels() {
  uint16_t ch[CHANNELS];
  fillDistinct(ch);
  uint8_t payload[RC_PAYLOAD_LEN];
  packChannels(ch, payload);
  for (int i = 0; i < CHANNELS; i++)
    TEST_ASSERT_EQUAL_UINT16(ch[i], crsf::readChannel(payload, i));
}

void test_readChannel_max_value_all_ones() {
  uint8_t payload[RC_PAYLOAD_LEN];
  memset(payload, 0xFF, RC_PAYLOAD_LEN);
  for (int i = 0; i < CHANNELS; i++)
    TEST_ASSERT_EQUAL_UINT16(0x7FF, crsf::readChannel(payload, i));
}

void test_readChannel_isolated_from_neighbours() {
  // Solo il canale 2 (offset 22 bit: cade su 3 byte) è a fondo scala,
  // i vicini devono restare a zero.
  uint16_t ch[CHANNELS] = {0};
  ch[2] = 0x7FF;
  uint8_t payload[RC_PAYLOAD_LEN];
  packChannels(ch, payload);
  TEST_ASSERT_EQUAL_UINT16(0, crsf::readChannel(payload, 1));
  TEST_ASSERT_EQUAL_UINT16(0x7FF, crsf::readChannel(payload, 2));
  TEST_ASSERT_EQUAL_UINT16(0, crsf::readChannel(payload, 3));
}

// ---------- CrsfParser ----------

void test_parser_decodes_valid_rc_frame() {
  uint16_t ch[CHANNELS];
  fillDistinct(ch);
  uint8_t frame[RC_FRAME_LEN];
  int n = buildRcFrame(ch, frame);

  CrsfParser p;
  // feed() deve tornare true una sola volta, sull'ultimo byte (il CRC).
  for (int i = 0; i < n - 1; i++)
    TEST_ASSERT_FALSE(p.feed(frame[i]));
  TEST_ASSERT_TRUE(p.feed(frame[n - 1]));

  for (int i = 0; i < CHANNELS; i++)
    TEST_ASSERT_EQUAL_UINT16(ch[i], p.getChannel(i));
}

void test_parser_rejects_bad_crc_and_keeps_old_channels() {
  uint16_t good[CHANNELS], bad[CHANNELS];
  fillDistinct(good);
  for (int i = 0; i < CHANNELS; i++)
    bad[i] = CH_MAX;

  uint8_t frame[RC_FRAME_LEN];
  CrsfParser p;
  buildRcFrame(good, frame);
  TEST_ASSERT_EQUAL(1, feedAll(p, frame, RC_FRAME_LEN));

  buildRcFrame(bad, frame);
  frame[RC_FRAME_LEN - 1] ^= 0xFF; // CRC corrotto
  TEST_ASSERT_EQUAL(0, feedAll(p, frame, RC_FRAME_LEN));

  for (int i = 0; i < CHANNELS; i++)
    TEST_ASSERT_EQUAL_UINT16(good[i], p.getChannel(i));
}

void test_parser_ignores_non_rc_frame_types() {
  uint8_t payload[10] = {100, 0, 50, 10, 1, 2, 3, 4, 5, 6};
  uint8_t frame[32];
  int n = buildFrame(TYPE_LINK_STATS, payload, sizeof(payload), frame);
  CrsfParser p;
  TEST_ASSERT_EQUAL(0, feedAll(p, frame, n));
}

void test_parser_skips_garbage_before_sync() {
  uint16_t ch[CHANNELS];
  fillDistinct(ch);
  uint8_t buf[8 + RC_FRAME_LEN] = {0x00, 0xFF, 0x12, 0x34,
                                   0xC7, 0xC9, 0x16, 0x18};
  buildRcFrame(ch, buf + 8);
  CrsfParser p;
  TEST_ASSERT_EQUAL(1, feedAll(p, buf, sizeof(buf)));
  TEST_ASSERT_EQUAL_UINT16(ch[5], p.getChannel(5));
}

void test_parser_rejects_invalid_lengths_then_recovers() {
  const uint8_t badLens[] = {0, 1, 65, 255};
  uint16_t ch[CHANNELS];
  fillDistinct(ch);
  uint8_t frame[RC_FRAME_LEN];
  buildRcFrame(ch, frame);

  for (uint8_t len : badLens) {
    CrsfParser p;
    TEST_ASSERT_FALSE(p.feed(SYNC));
    TEST_ASSERT_FALSE(p.feed(len)); // torna in WAIT_SYNC
    TEST_ASSERT_EQUAL(1, feedAll(p, frame, RC_FRAME_LEN));
    TEST_ASSERT_EQUAL_UINT16(ch[0], p.getChannel(0));
  }
}

void test_parser_decodes_consecutive_frames() {
  uint16_t a[CHANNELS], b[CHANNELS];
  fillDistinct(a);
  for (int i = 0; i < CHANNELS; i++)
    b[i] = CH_MID;

  uint8_t stream[2 * RC_FRAME_LEN];
  buildRcFrame(a, stream);
  buildRcFrame(b, stream + RC_FRAME_LEN);

  CrsfParser p;
  TEST_ASSERT_EQUAL(2, feedAll(p, stream, sizeof(stream)));
  for (int i = 0; i < CHANNELS; i++)
    TEST_ASSERT_EQUAL_UINT16(CH_MID, p.getChannel(i));
}

void test_parser_resyncs_after_truncated_frame() {
  // Un frame tagliato a metà seguito da frame validi: il parser deve
  // riagganciarsi e alla fine riportare i canali dell'ultimo frame buono.
  uint16_t ch[CHANNELS];
  fillDistinct(ch);
  uint8_t frame[RC_FRAME_LEN];
  buildRcFrame(ch, frame);

  CrsfParser p;
  feedAll(p, frame, 12); // troncato
  feedAll(p, frame, RC_FRAME_LEN);
  feedAll(p, frame, RC_FRAME_LEN);
  TEST_ASSERT_EQUAL(1, feedAll(p, frame, RC_FRAME_LEN));
  for (int i = 0; i < CHANNELS; i++)
    TEST_ASSERT_EQUAL_UINT16(ch[i], p.getChannel(i));
}

void test_parser_channels_default_to_zero() {
  CrsfParser p;
  for (int i = 0; i < CHANNELS; i++)
    TEST_ASSERT_EQUAL_UINT16(0, p.getChannel(i));
}

// ---------- runner ----------

static int runAllTests() {
  UNITY_BEGIN();
  RUN_TEST(test_crc8_empty_is_zero);
  RUN_TEST(test_crc8_dvb_s2_check_value);
  RUN_TEST(test_crc8_detects_single_bit_flip);
  RUN_TEST(test_readChannel_roundtrip_all_channels);
  RUN_TEST(test_readChannel_max_value_all_ones);
  RUN_TEST(test_readChannel_isolated_from_neighbours);
  RUN_TEST(test_parser_decodes_valid_rc_frame);
  RUN_TEST(test_parser_rejects_bad_crc_and_keeps_old_channels);
  RUN_TEST(test_parser_ignores_non_rc_frame_types);
  RUN_TEST(test_parser_skips_garbage_before_sync);
  RUN_TEST(test_parser_rejects_invalid_lengths_then_recovers);
  RUN_TEST(test_parser_decodes_consecutive_frames);
  RUN_TEST(test_parser_resyncs_after_truncated_frame);
  RUN_TEST(test_parser_channels_default_to_zero);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000); // tempo al monitor seriale di agganciarsi
  runAllTests();
}
void loop() {}
#else
int main(int, char **) { return runAllTests(); }
#endif
