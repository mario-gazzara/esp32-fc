// Test Unity della libreria fc_protocol. Gira sia in locale
// (pio test -e native) sia sulla scheda (pio test -e esp32dev).
// Stessi casi dei test doctest in test_host/test_fc_protocol.cpp.
#include <unity.h>

#include <cmath>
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

// I valori del vettore set_tuning.
static const TuningMsg TUNING{{1.5f, 20.0f, 0.015625f, 670},
                              {1.75f, 21.0f, 0.0234375f, 600},
                              {1.5f, 20.0f, 0.0f, 400}};

// Un campione di BLACKBOX_SAMPLES.
static BlackboxSample sampleFrom(const float *values) {
  BlackboxSample sample{};
  sample.timeUs = uint32_t(values[0]);

  BlackboxAxis *axes[] = {&sample.roll, &sample.pitch, &sample.yaw};
  for (int a = 0; a < 3; a++) {
    const float *v = values + 1 + a * 5;
    *axes[a] = {v[0], v[1], v[2], v[3], v[4]};
  }

  for (int m = 0; m < MOTORS; m++)
    sample.motors[m] = values[16 + m];
  return sample;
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
  ChannelMapMsg msg{1, 2, 0, 3, 4, 5};
  assertMatchesVector("set_channel_map_taer", out,
                      encodeSetChannelMap(msg, out));
}

void test_encode_set_motor_direction() {
  uint8_t out[MAX_FRAME];
  MotorDirectionMsg msg{1, 1};
  assertMatchesVector("set_motor_direction_1_reversed", out,
                      encodeSetMotorDirection(msg, out));
}

void test_encode_set_tuning() {
  uint8_t out[MAX_FRAME];
  assertMatchesVector("set_tuning", out, encodeSetTuning(TUNING, out));
}

void test_encode_config() {
  uint8_t out[MAX_FRAME];
  ConfigMsg msg{3, 5, 10, {0, 1, 2, 3, 4, 5}, TUNING};
  assertMatchesVector("config_3_5_10_aetr_tuning", out,
                      encodeConfig(msg, out));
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

void test_encode_blackbox_status() {
  uint8_t out[MAX_FRAME];
  BlackboxStatusMsg msg{7, 3650, 4095, 1000, 0};
  assertMatchesVector("blackbox_status", out, encodeBlackboxStatus(msg, out));
}

void test_encode_blackbox_read() {
  uint8_t out[MAX_FRAME];
  BlackboxReadMsg msg{7, 100, 250};
  assertMatchesVector("blackbox_read", out, encodeBlackboxRead(msg, out));
}

void test_encode_calibrate_gyro() {
  uint8_t out[MAX_FRAME];
  assertMatchesVector("calibrate_gyro", out, encodeCalibrateGyro(out));
}

void test_encode_blackbox_data() {
  // Fuori scala al limite: vedi BLACKBOX_SAMPLES.
  uint8_t samples[2][BLACKBOX_SAMPLE_LEN];
  encodeBlackboxSample(sampleFrom(BLACKBOX_SAMPLES[0]), samples[0]);
  encodeBlackboxSample(sampleFrom(BLACKBOX_SAMPLES[1]), samples[1]);
  const uint8_t *pointers[] = {samples[0], samples[1]};

  uint8_t out[MAX_FRAME];
  assertMatchesVector("blackbox_data", out,
                      encodeBlackboxData(7, 100, pointers, 2, out));
}

void test_encode_blackbox_data_at_most_5_samples() {
  uint8_t sample[BLACKBOX_SAMPLE_LEN] = {};
  const uint8_t *pointers[6] = {sample, sample, sample,
                                sample, sample, sample};

  uint8_t out[MAX_FRAME];
  size_t length = encodeBlackboxData(7, 0, pointers, 6, out);
  TEST_ASSERT_EQUAL_UINT8(BLACKBOX_SAMPLES_PER_FRAME, out[3 + 4]);
  TEST_ASSERT_EQUAL(OVERHEAD + 5 + 5 * BLACKBOX_SAMPLE_LEN, length);
  TEST_ASSERT_TRUE(length <= MAX_FRAME);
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

void test_decode_set_motor_direction() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("set_motor_direction_1_reversed", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL(1, feedAll(parser, frame, length));

  MotorDirectionMsg msg{0, 0};
  TEST_ASSERT_TRUE(decodeSetMotorDirection(parser.getPayload(),
                                           parser.getLength(), msg));
  TEST_ASSERT_EQUAL_UINT8(1, msg.motor);
  TEST_ASSERT_EQUAL_UINT8(1, msg.reversed);

  const uint8_t three[3] = {1, 2, 3};
  TEST_ASSERT_FALSE(decodeSetMotorDirection(three, 1, msg));
  TEST_ASSERT_FALSE(decodeSetMotorDirection(three, 3, msg));
}

void test_decode_set_tuning() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("set_tuning", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL(1, feedAll(parser, frame, length));

  TuningMsg msg{};
  TEST_ASSERT_TRUE(
      decodeSetTuning(parser.getPayload(), parser.getLength(), msg));
  // Valori esatti in float: si possono confrontare con ==.
  TEST_ASSERT_TRUE(msg.roll.p == 1.5f);
  TEST_ASSERT_TRUE(msg.roll.i == 20.0f);
  TEST_ASSERT_TRUE(msg.roll.d == 0.015625f);
  TEST_ASSERT_EQUAL_UINT16(670, msg.roll.rate);
  TEST_ASSERT_TRUE(msg.pitch.p == 1.75f);
  TEST_ASSERT_TRUE(msg.pitch.i == 21.0f);
  TEST_ASSERT_TRUE(msg.pitch.d == 0.0234375f);
  TEST_ASSERT_EQUAL_UINT16(600, msg.pitch.rate);
  TEST_ASSERT_TRUE(msg.yaw.p == 1.5f);
  TEST_ASSERT_TRUE(msg.yaw.i == 20.0f);
  TEST_ASSERT_TRUE(msg.yaw.d == 0.0f);
  TEST_ASSERT_EQUAL_UINT16(400, msg.yaw.rate);

  const uint8_t buffer[43] = {};
  TEST_ASSERT_FALSE(decodeSetTuning(buffer, 41, msg));
  TEST_ASSERT_FALSE(decodeSetTuning(buffer, 43, msg));
}

void test_is_valid_tuning() {
  const AxisTuningMsg ok{1.5f, 20.0f, 0.015625f, 670};
  const AxisTuningMsg top{MAX_P, MAX_I, MAX_D, MAX_RATE};
  const AxisTuningMsg zero{0.0f, 0.0f, 0.0f, 0};
  TEST_ASSERT_TRUE(isValidTuning(TUNING));
  TEST_ASSERT_TRUE(isValidTuning({top, zero, top}));

  const AxisTuningMsg wrong[] = {
      {10.01f, 20.0f, 0.015625f, 670}, {1.5f, 100.1f, 0.015625f, 670},
      {1.5f, 20.0f, 0.201f, 670},      {1.5f, 20.0f, 0.015625f, 2001},
      {-0.01f, 20.0f, 0.015625f, 670}, {1.5f, -1.0f, 0.015625f, 670},
      {1.5f, 20.0f, NAN, 670},         {INFINITY, 20.0f, 0.015625f, 670},
  };
  for (const AxisTuningMsg &axis : wrong) {
    TEST_ASSERT_FALSE(isValidTuning({ok, axis, ok}));
  }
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
  TEST_ASSERT_EQUAL_UINT8(5, msg.record);

  const uint8_t seven[7] = {0, 1, 2, 3, 4, 5, 6};
  TEST_ASSERT_FALSE(decodeSetChannelMap(seven, 5, msg));
  TEST_ASSERT_FALSE(decodeSetChannelMap(seven, 7, msg));
}

void test_is_valid_channel_map() {
  TEST_ASSERT_TRUE(isValidChannelMap({0, 1, 2, 3, 4, 5}));
  TEST_ASSERT_TRUE(isValidChannelMap({1, 2, 0, 3, 15, 14}));
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 3, 0, 5}));  // doppio
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 2, 4, 5}));  // doppio
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 3, 4, 4}));  // doppio
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 3, 16, 5})); // non esiste
  TEST_ASSERT_FALSE(isValidChannelMap({0, 1, 2, 3, 4, 16})); // non esiste
}

void test_decode_blackbox_read() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("blackbox_read", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL(1, feedAll(parser, frame, length));

  BlackboxReadMsg msg{};
  TEST_ASSERT_TRUE(
      decodeBlackboxRead(parser.getPayload(), parser.getLength(), msg));
  TEST_ASSERT_EQUAL_UINT16(7, msg.id);
  TEST_ASSERT_EQUAL_UINT16(100, msg.first);
  TEST_ASSERT_EQUAL_UINT16(250, msg.count);

  TEST_ASSERT_FALSE(decodeBlackboxRead(frame + 3, 5, msg));
  TEST_ASSERT_FALSE(decodeBlackboxRead(frame + 3, 7, msg));
}

void test_decode_calibrate_gyro() {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes("calibrate_gyro", frame);
  FrameParser parser;
  TEST_ASSERT_EQUAL(1, feedAll(parser, frame, length));

  TEST_ASSERT_EQUAL_UINT8(CALIBRATE_GYRO, parser.getType());
  TEST_ASSERT_TRUE(
      decodeCalibrateGyro(parser.getPayload(), parser.getLength()));
  TEST_ASSERT_FALSE(decodeCalibrateGyro(frame + 3, 1));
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

void test_session_set_motor_direction_without_hello_ignored() {
  Session session;
  deliver(session, "set_motor_direction_1_reversed", 1000);
  MotorDirectionMsg msg{0, 0};
  TEST_ASSERT_FALSE(session.takeMotorDirection(msg));
}

void test_session_set_motor_direction_is_taken_once() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_motor_direction_1_reversed", 2000);

  MotorDirectionMsg msg{0, 0};
  TEST_ASSERT_TRUE(session.takeMotorDirection(msg));
  TEST_ASSERT_EQUAL_UINT8(1, msg.motor);
  TEST_ASSERT_EQUAL_UINT8(1, msg.reversed);
  TEST_ASSERT_FALSE(session.takeMotorDirection(msg));
}

void test_session_set_motor_direction_out_of_range_ignored() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_motor_direction_4", 2000);
  deliver(session, "set_motor_direction_reversed_2", 3000);
  MotorDirectionMsg msg{0, 0};
  TEST_ASSERT_FALSE(session.takeMotorDirection(msg));
}

void test_session_set_tuning_without_hello_ignored() {
  Session session;
  deliver(session, "set_tuning", 1000);
  TuningMsg msg{};
  TEST_ASSERT_FALSE(session.takeTuning(msg));
}

void test_session_set_tuning_is_taken_once() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_tuning", 2000);

  TuningMsg msg{};
  TEST_ASSERT_TRUE(session.takeTuning(msg));
  TEST_ASSERT_TRUE(msg.pitch.p == 1.75f);
  TEST_ASSERT_EQUAL_UINT16(400, msg.yaw.rate);
  TEST_ASSERT_FALSE(session.takeTuning(msg));
}

void test_session_set_tuning_out_of_range_ignored() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "set_tuning_p_11", 2000);
  deliver(session, "set_tuning_d_nan", 3000);
  deliver(session, "set_tuning_rate_2001", 4000);
  TuningMsg msg{};
  TEST_ASSERT_FALSE(session.takeTuning(msg));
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
  TEST_ASSERT_EQUAL_UINT8(5, msg.record);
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

void test_session_blackbox_read_without_hello_ignored() {
  Session session;
  deliver(session, "blackbox_read", 1000);
  BlackboxReadMsg msg{};
  TEST_ASSERT_FALSE(session.takeBlackboxRead(msg));
}

void test_session_blackbox_read_is_taken_once() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "blackbox_read", 2000);

  BlackboxReadMsg msg{};
  TEST_ASSERT_TRUE(session.takeBlackboxRead(msg));
  TEST_ASSERT_EQUAL_UINT16(100, msg.first);
  TEST_ASSERT_EQUAL_UINT16(250, msg.count);
  TEST_ASSERT_FALSE(session.takeBlackboxRead(msg));
}

void test_session_calibrate_gyro_without_hello_ignored() {
  Session session;
  deliver(session, "calibrate_gyro", 1000);
  TEST_ASSERT_FALSE(session.takeGyroCalibration());
}

void test_session_calibrate_gyro_is_taken_once() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "calibrate_gyro", 2000);

  TEST_ASSERT_TRUE(session.takeGyroCalibration());
  TEST_ASSERT_FALSE(session.takeGyroCalibration());
}

void test_session_calibrate_gyro_wrong_length_ignored() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "calibrate_gyro_1_byte", 2000);
  TEST_ASSERT_FALSE(session.takeGyroCalibration());
}

void test_session_blackbox_read_of_zero_ignored() {
  Session session;
  deliver(session, "hello_v1", 1000);

  uint8_t frame[MAX_FRAME];
  encodeBlackboxRead({7, 100, 0}, frame);
  session.handleFrame(frame[2], frame + 3, frame[1], 2000);

  BlackboxReadMsg msg{};
  TEST_ASSERT_FALSE(session.takeBlackboxRead(msg));
}

void test_session_blackbox_read_forgotten_on_timeout() {
  Session session;
  deliver(session, "hello_v1", 1000);
  deliver(session, "blackbox_read", 2000);
  session.update(1000 + Session::TIMEOUT_US);

  BlackboxReadMsg msg{};
  TEST_ASSERT_FALSE(session.takeBlackboxRead(msg));
}

static int runTests() {
  UNITY_BEGIN();
  RUN_TEST(test_crc8_standard_vector);
  RUN_TEST(test_encode_hello);
  RUN_TEST(test_encode_set_streams);
  RUN_TEST(test_encode_set_alignment);
  RUN_TEST(test_encode_set_deadband);
  RUN_TEST(test_encode_set_channel_map);
  RUN_TEST(test_encode_set_motor_direction);
  RUN_TEST(test_encode_set_tuning);
  RUN_TEST(test_encode_config);
  RUN_TEST(test_encode_info);
  RUN_TEST(test_encode_imu);
  RUN_TEST(test_encode_rc);
  RUN_TEST(test_encode_status);
  RUN_TEST(test_encode_battery);
  RUN_TEST(test_encode_blackbox_status);
  RUN_TEST(test_encode_blackbox_read);
  RUN_TEST(test_encode_calibrate_gyro);
  RUN_TEST(test_encode_blackbox_data);
  RUN_TEST(test_encode_blackbox_data_at_most_5_samples);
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
  RUN_TEST(test_decode_set_motor_direction);
  RUN_TEST(test_decode_set_tuning);
  RUN_TEST(test_is_valid_tuning);
  RUN_TEST(test_decode_set_channel_map);
  RUN_TEST(test_is_valid_channel_map);
  RUN_TEST(test_decode_blackbox_read);
  RUN_TEST(test_decode_calibrate_gyro);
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
  RUN_TEST(test_session_set_motor_direction_without_hello_ignored);
  RUN_TEST(test_session_set_motor_direction_is_taken_once);
  RUN_TEST(test_session_set_motor_direction_out_of_range_ignored);
  RUN_TEST(test_session_set_tuning_without_hello_ignored);
  RUN_TEST(test_session_set_tuning_is_taken_once);
  RUN_TEST(test_session_set_tuning_out_of_range_ignored);
  RUN_TEST(test_session_set_channel_map_without_hello_ignored);
  RUN_TEST(test_session_set_channel_map_is_taken_once);
  RUN_TEST(test_session_set_channel_map_invalid_ignored);
  RUN_TEST(test_session_blackbox_read_without_hello_ignored);
  RUN_TEST(test_session_blackbox_read_is_taken_once);
  RUN_TEST(test_session_blackbox_read_of_zero_ignored);
  RUN_TEST(test_session_calibrate_gyro_without_hello_ignored);
  RUN_TEST(test_session_calibrate_gyro_is_taken_once);
  RUN_TEST(test_session_calibrate_gyro_wrong_length_ignored);
  RUN_TEST(test_session_blackbox_read_forgotten_on_timeout);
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
