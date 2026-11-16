// Test Unity della libreria fc_protocol. Gira sia in locale
// (pio test -e native) sia sulla scheda (pio test -e esp32dev).
// Stessi casi dei test doctest in test_host/test_fc_protocol.cpp.
#include <unity.h>

#include <cstring>

#include "fc_protocol.h"
#include "fc_session.h"
#include "../common/fc_protocol_vectors.h"

using namespace fcp;
using namespace fcp_test;

void setUp() {}
void tearDown() {}

static void assertMatchesVector(const char *name, const uint8_t *frame,
                                size_t length) {
  uint8_t expected[MAX_FRAME];
  size_t expectedLength = vectorBytes(name, expected);
  TEST_ASSERT_TRUE_MESSAGE(expectedLength > 0, name);
  TEST_ASSERT_EQUAL_UINT_MESSAGE(expectedLength, length, name);
  TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(expected, frame, length, name);
}

static int feedAll(FrameParser &parser, const uint8_t *data,
                   size_t length) {
  int frames = 0;
  for (size_t i = 0; i < length; i++)
    if (parser.feed(data[i]))
      frames++;
  return frames;
}

// ---------- crc8 ----------

void test_crc8_standard_vector() {
  const uint8_t msg[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX8(0xBC, computeCrc8(msg, sizeof(msg)));
}

// ---------- codifica ----------

void test_encode_hello() {
  uint8_t out[MAX_FRAME];
  assertMatchesVector("hello_v1", out, encodeHello(1, out));
}

void test_encode_set_streams() {
  uint8_t out[MAX_FRAME];
  SetStreamsMsg msg{100, 50};
  assertMatchesVector("set_streams_100_50", out,
                      encodeSetStreams(msg, out));
}

void test_encode_set_alignment() {
  uint8_t out[MAX_FRAME];
  assertMatchesVector("set_alignment_3", out, encodeSetAlignment(3, out));
}

void test_encode_set_deadband() {
  uint8_t out[MAX_FRAME];
  DeadbandMsg msg{5, 10};
  assertMatchesVector("set_deadband_5_10", out,
                      encodeSetDeadband(msg, out));
}

void test_encode_set_channel_map() {
  uint8_t out[MAX_FRAME];
  ChannelMapMsg msg{1, 2, 0, 3, 4};
  assertMatchesVector("set_channel_map_taer", out,
                      encodeSetChannelMap(msg, out));
}

void test_encode_config() {
  uint8_t out[MAX_FRAME];
  ConfigMsg msg{3, 5, 10, {0, 1, 2, 3, 4}};
  assertMatchesVector("config_3_5_10_aetr", out, encodeConfig(msg, out));
}

void test_encode_info() {
  uint8_t out[MAX_FRAME];
  assertMatchesVector("info_v1", out, encodeInfo(1, "esp32-fc", out));
}

void test_encode_imu() {
  uint8_t out[MAX_FRAME];
  ImuMsg msg{123456, 0.0f, -0.5f, 1.0f, 10.0f, -2.5f, 0.25f};
  assertMatchesVector("imu", out, encodeImu(msg, out));
}

void test_encode_rc() {
  uint8_t out[MAX_FRAME];
  RcMsg msg{};
  msg.timeUs = 1000000;
  memcpy(msg.channels, RC_CHANNELS, sizeof(msg.channels));
  msg.framesPerSecond = 150;
  assertMatchesVector("rc", out, encodeRc(msg, out));
}

void test_encode_status() {
  uint8_t out[MAX_FRAME];
  StatusMsg msg{1000, 3, 420, 61000};
  assertMatchesVector("status", out, encodeStatus(msg, out));
}

void test_encode_battery() {
  uint8_t out[MAX_FRAME];
  BatteryMsg msg{24350, 2213};
  assertMatchesVector("battery", out, encodeBattery(msg, out));
}

void test_encode_log_utf8() {
  uint8_t out[MAX_FRAME];
  assertMatchesVector(
      "log_warning", out,
      encodeLog(LogLevel::Warning, "gyro 0.5 °/s", out));
}

void test_encode_null_text() {
  uint8_t out[MAX_FRAME];
  TEST_ASSERT_EQUAL_UINT(OVERHEAD + 1,
                         encodeLog(LogLevel::Info, nullptr, out));
  TEST_ASSERT_EQUAL_UINT8(1, out[1]);
}

void test_encode_long_text_is_truncated() {
  char text[301];
  memset(text, 'a', 300);
  text[300] = '\0';

  uint8_t out[MAX_FRAME];
  size_t length = encodeLog(LogLevel::Debug, text, out);
  TEST_ASSERT_EQUAL_UINT(MAX_FRAME, length);
  TEST_ASSERT_EQUAL_UINT8(255, out[1]);

  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, out, length));
  TEST_ASSERT_EQUAL_UINT8(255, parser.getLength());
}

void test_truncation_does_not_split_utf8() {
  // 253 'a' + "°" (C2 B0) = 255 byte: il ° sta a cavallo del limite di 254,
  // quindi va tolto tutto, non solo il secondo byte.
  char text[256];
  memset(text, 'a', 253);
  strcpy(text + 253, "°");

  uint8_t out[MAX_FRAME];
  encodeLog(LogLevel::Debug, text, out);
  TEST_ASSERT_EQUAL_UINT8(1 + 253, out[1]);
  TEST_ASSERT_EQUAL_UINT8('a', out[3 + 1 + 252]);
}

// ---------- parser ----------

void test_parser_accepts_all_vectors_on_last_byte() {
  for (const Vector &v : VECTORS) {
    uint8_t frame[MAX_FRAME];
    size_t length = fromHex(v.hex, frame);

    FrameParser parser;
    for (size_t i = 0; i + 1 < length; i++)
      TEST_ASSERT_FALSE_MESSAGE(parser.feed(frame[i]), v.name);
    TEST_ASSERT_TRUE_MESSAGE(parser.feed(frame[length - 1]), v.name);

    TEST_ASSERT_EQUAL_UINT8_MESSAGE(frame[2], parser.getType(), v.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(frame[1], parser.getLength(), v.name);
    if (frame[1] > 0)
      TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(frame + 3, parser.getPayload(),
                                           frame[1], v.name);
  }
}

void test_parser_ignores_text_before_frame() {
  const char *text = "Accel [g]: x=0.00\nCH: 992 992\n";
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("status", frame);

  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(
      0, feedAll(parser, reinterpret_cast<const uint8_t *>(text),
                 strlen(text)));
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length));
  TEST_ASSERT_EQUAL_UINT8(STATUS, parser.getType());
}

void test_parser_bad_crc_then_good_frame() {
  uint8_t bad[MAX_FRAME];
  size_t badLength = vectorBytes("imu", bad);
  bad[10] ^= 0x01; // un bit cambiato nel payload

  uint8_t good[MAX_FRAME];
  size_t goodLength = vectorBytes("hello_v1", good);

  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(0, feedAll(parser, bad, badLength));
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, good, goodLength));
  TEST_ASSERT_EQUAL_UINT8(HELLO, parser.getType());
}

void test_parser_back_to_back_frames() {
  uint8_t stream[2 * MAX_FRAME];
  size_t length = vectorBytes("rc", stream);
  length += vectorBytes("status", stream + length);
  length += vectorBytes("log_warning", stream + length);

  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(3, feedAll(parser, stream, length));
  TEST_ASSERT_EQUAL_UINT8(LOG, parser.getType());
}

void test_parser_empty_payload_unknown_type() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("empty_payload_type_7f", frame);

  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length));
  TEST_ASSERT_EQUAL_UINT8(0x7F, parser.getType());
  TEST_ASSERT_EQUAL_UINT8(0, parser.getLength());
}

// ---------- decodifica ----------

void test_decode_hello() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("hello_v1", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length));

  uint8_t version = 0;
  TEST_ASSERT_TRUE(
      decodeHello(parser.getPayload(), parser.getLength(), version));
  TEST_ASSERT_EQUAL_UINT8(1, version);
}

void test_decode_set_streams() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("set_streams_100_50", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length));

  SetStreamsMsg msg{};
  TEST_ASSERT_TRUE(
      decodeSetStreams(parser.getPayload(), parser.getLength(), msg));
  TEST_ASSERT_EQUAL_UINT16(100, msg.imuHz);
  TEST_ASSERT_EQUAL_UINT16(50, msg.rcHz);
}

void test_decode_set_alignment() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("set_alignment_3", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length));

  uint8_t alignment = 0;
  TEST_ASSERT_TRUE(
      decodeSetAlignment(parser.getPayload(), parser.getLength(),
                         alignment));
  TEST_ASSERT_EQUAL_UINT8(3, alignment);

  const uint8_t two[2] = {1, 2};
  TEST_ASSERT_FALSE(decodeSetAlignment(two, 0, alignment));
  TEST_ASSERT_FALSE(decodeSetAlignment(two, 2, alignment));
}

void test_decode_set_deadband() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("set_deadband_5_10", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length));

  DeadbandMsg msg{0, 0};
  TEST_ASSERT_TRUE(
      decodeSetDeadband(parser.getPayload(), parser.getLength(), msg));
  TEST_ASSERT_EQUAL_UINT8(5, msg.deadband);
  TEST_ASSERT_EQUAL_UINT8(10, msg.yawDeadband);

  const uint8_t three[3] = {1, 2, 3};
  TEST_ASSERT_FALSE(decodeSetDeadband(three, 1, msg));
  TEST_ASSERT_FALSE(decodeSetDeadband(three, 3, msg));
}

void test_decode_set_channel_map() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("set_channel_map_taer", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL_INT(1, feedAll(parser, frame, length));

  ChannelMapMsg msg{};
  TEST_ASSERT_TRUE(decodeSetChannelMap(parser.getPayload(),
                                       parser.getLength(), msg));
  TEST_ASSERT_EQUAL_UINT8(1, msg.roll);
  TEST_ASSERT_EQUAL_UINT8(2, msg.pitch);
  TEST_ASSERT_EQUAL_UINT8(0, msg.throttle);
  TEST_ASSERT_EQUAL_UINT8(3, msg.yaw);
  TEST_ASSERT_EQUAL_UINT8(4, msg.arm);

  const uint8_t six[6] = {0, 1, 2, 3, 4, 5};
  TEST_ASSERT_FALSE(decodeSetChannelMap(six, 4, msg));
  TEST_ASSERT_FALSE(decodeSetChannelMap(six, 6, msg));
}

void test_is_valid_channel_map() {
  TEST_ASSERT_TRUE(isValidChannelMap({0, 1, 2, 3, 4}));
  TEST_ASSERT_TRUE(isValidChannelMap({1, 2, 0, 3, 15}));
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 3, 0}));  // doppio
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 2, 4}));  // doppio
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 3, 16})); // non esiste
}

void test_decode_wrong_length() {
  const uint8_t payload[5] = {1, 2, 3, 4, 5};
  uint8_t version = 0;
  SetStreamsMsg msg{};
  TEST_ASSERT_FALSE(decodeHello(payload, 0, version));
  TEST_ASSERT_FALSE(decodeHello(payload, 2, version));
  TEST_ASSERT_FALSE(decodeSetStreams(payload, 3, msg));
  TEST_ASSERT_FALSE(decodeSetStreams(payload, 5, msg));
}

// ---------- sessione ----------

static Session::Reply deliver(Session &session, const char *name,
                              uint32_t nowUs) {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes(name, frame);
  TEST_ASSERT_TRUE_MESSAGE(length > 0, name);
  return session.handleFrame(frame[2], frame + 3, frame[1], nowUs);
}

static void sendSetStreams(Session &session, uint16_t imuHz,
                           uint16_t rcHz, uint32_t nowUs) {
  uint8_t frame[MAX_FRAME];
  encodeSetStreams({imuHz, rcHz}, frame);
  session.handleFrame(frame[2], frame + 3, frame[1], nowUs);
}

void test_session_starts_disconnected() {
  Session session;
  session.update(5000000);
  TEST_ASSERT_FALSE(session.isConnected());
  TEST_ASSERT_EQUAL_UINT16(0, session.getImuHz());
  TEST_ASSERT_EQUAL_UINT16(0, session.getRcHz());
}

void test_session_hello_connects_and_replies_info() {
  Session session;
  TEST_ASSERT_TRUE(deliver(session, "hello_v1", 1000) ==
                   Session::Reply::Info);
  TEST_ASSERT_TRUE(session.isConnected());
}

void test_session_hello_wrong_length_ignored() {
  Session session;
  const uint8_t payload[2] = {1, 0};
  TEST_ASSERT_TRUE(session.handleFrame(HELLO, payload, 2, 1000) ==
                   Session::Reply::None);
  TEST_ASSERT_FALSE(session.isConnected());
}

void test_session_set_streams_without_hello_ignored() {
  Session session;
  sendSetStreams(session, 100, 50, 1000);
  TEST_ASSERT_EQUAL_UINT16(0, session.getImuHz());
  TEST_ASSERT_EQUAL_UINT16(0, session.getRcHz());
}

void test_session_set_streams_after_hello() {
  Session session;
  deliver(session, "hello_v1", 1000);
  TEST_ASSERT_TRUE(deliver(session, "set_streams_100_50", 2000) ==
                   Session::Reply::None);
  TEST_ASSERT_EQUAL_UINT16(100, session.getImuHz());
  TEST_ASSERT_EQUAL_UINT16(50, session.getRcHz());
}

void test_session_rates_are_clamped() {
  Session session;
  deliver(session, "hello_v1", 1000);
  sendSetStreams(session, 5000, 400, 2000);
  TEST_ASSERT_EQUAL_UINT16(MAX_IMU_HZ, session.getImuHz());
  TEST_ASSERT_EQUAL_UINT16(MAX_RC_HZ, session.getRcHz());
}

void test_session_timeout_disconnects_and_resets_rates() {
  Session session;
  deliver(session, "hello_v1", 1000000);
  deliver(session, "set_streams_100_50", 1000000);

  session.update(1000000 + Session::TIMEOUT_US - 1);
  TEST_ASSERT_TRUE(session.isConnected());

  session.update(1000000 + Session::TIMEOUT_US);
  TEST_ASSERT_FALSE(session.isConnected());
  TEST_ASSERT_EQUAL_UINT16(0, session.getImuHz());
  TEST_ASSERT_EQUAL_UINT16(0, session.getRcHz());
}

void test_session_each_hello_extends_timeout() {
  Session session;
  deliver(session, "hello_v1", 0);
  deliver(session, "hello_v1", 2000000);
  session.update(4000000); // 4 s dal primo, 2 s dall'ultimo
  TEST_ASSERT_TRUE(session.isConnected());
}

void test_session_timeout_across_micros_wraparound() {
  Session session;
  deliver(session, "hello_v1", 0xFFFFFF00u);
  session.update(1000000); // ~1 s dopo, oltre lo zero
  TEST_ASSERT_TRUE(session.isConnected());
  session.update(0xFFFFFF00u + Session::TIMEOUT_US);
  TEST_ASSERT_FALSE(session.isConnected());
}

void test_session_ignores_unknown_and_outgoing_types() {
  Session session;
  TEST_ASSERT_TRUE(deliver(session, "empty_payload_type_7f", 1000) ==
                   Session::Reply::None);
  TEST_ASSERT_TRUE(deliver(session, "status", 1000) ==
                   Session::Reply::None);
  TEST_ASSERT_FALSE(session.isConnected());
}

void test_session_set_alignment_without_hello_ignored() {
  Session session;
  deliver(session, "set_alignment_3", 1000);
  uint8_t alignment = 0;
  TEST_ASSERT_FALSE(session.takeAlignment(alignment));
}

void test_session_set_alignment_is_taken_once() {
  Session session;
  deliver(session, "hello_v1", 1000);
  TEST_ASSERT_TRUE(deliver(session, "set_alignment_3", 2000) ==
                   Session::Reply::None);

  uint8_t alignment = 0;
  TEST_ASSERT_TRUE(session.takeAlignment(alignment));
  TEST_ASSERT_EQUAL_UINT8(3, alignment);
  TEST_ASSERT_FALSE(session.takeAlignment(alignment));
}

void test_session_set_alignment_out_of_range_ignored() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_alignment_8", 2000);
  uint8_t alignment = 0;
  TEST_ASSERT_FALSE(session.takeAlignment(alignment));
}

void test_session_set_deadband_without_hello_ignored() {
  Session session;
  deliver(session, "set_deadband_5_10", 1000);
  DeadbandMsg msg{0, 0};
  TEST_ASSERT_FALSE(session.takeDeadband(msg));
}

void test_session_set_deadband_is_taken_once() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_deadband_5_10", 2000);

  DeadbandMsg msg{0, 0};
  TEST_ASSERT_TRUE(session.takeDeadband(msg));
  TEST_ASSERT_EQUAL_UINT8(5, msg.deadband);
  TEST_ASSERT_EQUAL_UINT8(10, msg.yawDeadband);
  TEST_ASSERT_FALSE(session.takeDeadband(msg));
}

void test_session_set_deadband_out_of_range_ignored() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_deadband_101", 2000);
  DeadbandMsg msg{0, 0};
  TEST_ASSERT_FALSE(session.takeDeadband(msg));
}

void test_session_set_channel_map_without_hello_ignored() {
  Session session;
  deliver(session, "set_channel_map_taer", 1000);
  ChannelMapMsg msg{};
  TEST_ASSERT_FALSE(session.takeChannelMap(msg));
}

void test_session_set_channel_map_is_taken_once() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_channel_map_taer", 2000);

  ChannelMapMsg msg{};
  TEST_ASSERT_TRUE(session.takeChannelMap(msg));
  TEST_ASSERT_EQUAL_UINT8(0, msg.throttle);
  TEST_ASSERT_EQUAL_UINT8(4, msg.arm);
  TEST_ASSERT_FALSE(session.takeChannelMap(msg));
}

void test_session_set_channel_map_invalid_ignored() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_channel_map_duplicate", 2000);
  deliver(session, "set_channel_map_16", 3000);
  ChannelMapMsg msg{};
  TEST_ASSERT_FALSE(session.takeChannelMap(msg));
}

static int runTests() {
  UNITY_BEGIN();
  RUN_TEST(test_crc8_standard_vector);
  RUN_TEST(test_encode_hello);
  RUN_TEST(test_encode_set_streams);
  RUN_TEST(test_encode_set_alignment);
  RUN_TEST(test_encode_set_deadband);
  RUN_TEST(test_encode_set_channel_map);
  RUN_TEST(test_encode_config);
  RUN_TEST(test_encode_info);
  RUN_TEST(test_encode_imu);
  RUN_TEST(test_encode_rc);
  RUN_TEST(test_encode_status);
  RUN_TEST(test_encode_battery);
  RUN_TEST(test_encode_log_utf8);
  RUN_TEST(test_encode_null_text);
  RUN_TEST(test_encode_long_text_is_truncated);
  RUN_TEST(test_truncation_does_not_split_utf8);
  RUN_TEST(test_parser_accepts_all_vectors_on_last_byte);
  RUN_TEST(test_parser_ignores_text_before_frame);
  RUN_TEST(test_parser_bad_crc_then_good_frame);
  RUN_TEST(test_parser_back_to_back_frames);
  RUN_TEST(test_parser_empty_payload_unknown_type);
  RUN_TEST(test_decode_hello);
  RUN_TEST(test_decode_set_streams);
  RUN_TEST(test_decode_set_alignment);
  RUN_TEST(test_decode_set_deadband);
  RUN_TEST(test_decode_set_channel_map);
  RUN_TEST(test_is_valid_channel_map);
  RUN_TEST(test_decode_wrong_length);
  RUN_TEST(test_session_starts_disconnected);
  RUN_TEST(test_session_hello_connects_and_replies_info);
  RUN_TEST(test_session_hello_wrong_length_ignored);
  RUN_TEST(test_session_set_streams_without_hello_ignored);
  RUN_TEST(test_session_set_streams_after_hello);
  RUN_TEST(test_session_rates_are_clamped);
  RUN_TEST(test_session_timeout_disconnects_and_resets_rates);
  RUN_TEST(test_session_each_hello_extends_timeout);
  RUN_TEST(test_session_timeout_across_micros_wraparound);
  RUN_TEST(test_session_ignores_unknown_and_outgoing_types);
  RUN_TEST(test_session_set_alignment_without_hello_ignored);
  RUN_TEST(test_session_set_alignment_is_taken_once);
  RUN_TEST(test_session_set_alignment_out_of_range_ignored);
  RUN_TEST(test_session_set_deadband_without_hello_ignored);
  RUN_TEST(test_session_set_deadband_is_taken_once);
  RUN_TEST(test_session_set_deadband_out_of_range_ignored);
  RUN_TEST(test_session_set_channel_map_without_hello_ignored);
  RUN_TEST(test_session_set_channel_map_is_taken_once);
  RUN_TEST(test_session_set_channel_map_invalid_ignored);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000); // aspetta che il monitor seriale si colleghi
  runTests();
}
void loop() {}
#else
int main() { return runTests(); }
#endif
