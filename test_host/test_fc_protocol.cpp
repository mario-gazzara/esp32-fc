// Test doctest della libreria fc_protocol, da eseguire e debuggare in locale:
// `make -C test_host test` oppure la config VS Code
// "Debug host tests fc_protocol (doctest)". Stessi casi dei test Unity in
// test/test_fc_protocol.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cmath>
#include <cstring>
#include <string>

#include "fc_protocol.h"
#include "fc_session.h"
#include "fc_protocol_vectors.h"

using namespace std;
using namespace fcp;
using namespace fcp_test;

namespace {

// Confronta il frame prodotto dall'encoder con il vettore di riferimento.
void checkMatchesVector(const char *name, const uint8_t *frame, size_t length) {
  uint8_t expected[MAX_FRAME];
  size_t expectedLength = vectorBytes(name, expected);
  REQUIRE(expectedLength > 0);
  REQUIRE(length == expectedLength);
  CHECK(memcmp(frame, expected, length) == 0);
}

// Passa tutti i byte al parser e conta quanti frame validi ha trovato.
int feedAll(FrameParser &parser, const uint8_t *data, size_t length) {
  int frames = 0;
  for (size_t i = 0; i < length; i++)
    if (parser.feed(data[i]))
      frames++;
  return frames;
}

// I valori del vettore set_tuning.
const TuningMsg TUNING{{1.5f, 20.0f, 0.015625f, 670},
                       {1.75f, 21.0f, 0.0234375f, 600},
                       {1.5f, 20.0f, 0.0f, 400}};

// Un campione di BLACKBOX_SAMPLES.
BlackboxSample sampleFrom(const float *values) {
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

} // namespace

TEST_SUITE("crc8") {
  TEST_CASE("vettore standard CRC-8/DVB-S2: '123456789' -> 0xBC") {
    const uint8_t msg[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(computeCrc8(msg, sizeof(msg)) == 0xBC);
  }
}

TEST_SUITE("codifica") {
  TEST_CASE("HELLO") {
    uint8_t out[MAX_FRAME];
    checkMatchesVector("hello_v1", out, encodeHello(1, out));
  }

  TEST_CASE("SET_STREAMS") {
    uint8_t out[MAX_FRAME];
    SetStreamsMsg msg{100, 50};
    checkMatchesVector("set_streams_100_50", out,
                       encodeSetStreams(msg, out));
  }

  TEST_CASE("SET_ALIGNMENT") {
    uint8_t out[MAX_FRAME];
    checkMatchesVector("set_alignment_3", out,
                       encodeSetAlignment(3, out));
  }

  TEST_CASE("SET_DEADBAND") {
    uint8_t out[MAX_FRAME];
    DeadbandMsg msg{5, 10};
    checkMatchesVector("set_deadband_5_10", out,
                       encodeSetDeadband(msg, out));
  }

  TEST_CASE("SET_CHANNEL_MAP") {
    uint8_t out[MAX_FRAME];
    ChannelMapMsg msg{1, 2, 0, 3, 4, 5};
    checkMatchesVector("set_channel_map_taer", out,
                       encodeSetChannelMap(msg, out));
  }

  TEST_CASE("SET_MOTOR_DIRECTION") {
    uint8_t out[MAX_FRAME];
    MotorDirectionMsg msg{1, 1};
    checkMatchesVector("set_motor_direction_1_reversed", out,
                       encodeSetMotorDirection(msg, out));
  }

  TEST_CASE("SET_TUNING") {
    uint8_t out[MAX_FRAME];
    checkMatchesVector("set_tuning", out, encodeSetTuning(TUNING, out));
  }

  TEST_CASE("CONFIG") {
    uint8_t out[MAX_FRAME];
    ConfigMsg msg{3, 5, 10, {0, 1, 2, 3, 4, 5}, TUNING};
    checkMatchesVector("config_3_5_10_aetr_tuning", out,
                       encodeConfig(msg, out));
  }

  TEST_CASE("INFO") {
    uint8_t out[MAX_FRAME];
    checkMatchesVector("info_v1", out, encodeInfo(1, "esp32-fc", out));
  }

  TEST_CASE("IMU") {
    uint8_t out[MAX_FRAME];
    ImuMsg msg{123456, 0.0f, -0.5f, 1.0f, 10.0f, -2.5f, 0.25f};
    checkMatchesVector("imu", out, encodeImu(msg, out));
  }

  TEST_CASE("RC") {
    uint8_t out[MAX_FRAME];
    RcMsg msg{};
    msg.timeUs = 1000000;
    memcpy(msg.channels, RC_CHANNELS, sizeof(msg.channels));
    msg.framesPerSecond = 150;
    checkMatchesVector("rc", out, encodeRc(msg, out));
  }

  TEST_CASE("STATUS") {
    uint8_t out[MAX_FRAME];
    StatusMsg msg{1000, 3, 420, 61000};
    checkMatchesVector("status", out, encodeStatus(msg, out));
  }

  TEST_CASE("BATTERY") {
    uint8_t out[MAX_FRAME];
    BatteryMsg msg{24350, 2213};
    checkMatchesVector("battery", out, encodeBattery(msg, out));
  }

  TEST_CASE("BLACKBOX_STATUS") {
    uint8_t out[MAX_FRAME];
    BlackboxStatusMsg msg{7, 3650, 4095, 1000, 0};
    checkMatchesVector("blackbox_status", out,
                       encodeBlackboxStatus(msg, out));
  }

  TEST_CASE("BLACKBOX_READ") {
    uint8_t out[MAX_FRAME];
    BlackboxReadMsg msg{7, 100, 250};
    checkMatchesVector("blackbox_read", out, encodeBlackboxRead(msg, out));
  }

  TEST_CASE("CALIBRATE_GYRO") {
    uint8_t out[MAX_FRAME];
    checkMatchesVector("calibrate_gyro", out, encodeCalibrateGyro(out));
  }

  TEST_CASE("BLACKBOX_DATA: campioni codificati, fuori scala al limite") {
    uint8_t samples[2][BLACKBOX_SAMPLE_LEN];
    encodeBlackboxSample(sampleFrom(BLACKBOX_SAMPLES[0]), samples[0]);
    encodeBlackboxSample(sampleFrom(BLACKBOX_SAMPLES[1]), samples[1]);
    const uint8_t *pointers[] = {samples[0], samples[1]};

    uint8_t out[MAX_FRAME];
    checkMatchesVector("blackbox_data", out,
                       encodeBlackboxData(7, 100, pointers, 2, out));
  }

  TEST_CASE("BLACKBOX_DATA: al massimo 5 campioni per frame") {
    uint8_t sample[BLACKBOX_SAMPLE_LEN] = {};
    const uint8_t *pointers[6] = {sample, sample, sample,
                                  sample, sample, sample};

    uint8_t out[MAX_FRAME];
    size_t length = encodeBlackboxData(7, 0, pointers, 6, out);
    CHECK(out[3 + 4] == BLACKBOX_SAMPLES_PER_FRAME);
    CHECK(length == OVERHEAD + 5 + 5 * BLACKBOX_SAMPLE_LEN);
    CHECK(length <= MAX_FRAME);
  }

  TEST_CASE("LOG con un carattere UTF-8 di 2 byte") {
    uint8_t out[MAX_FRAME];
    checkMatchesVector(
        "log_warning", out,
        encodeLog(LogLevel::Warning, "gyro 0.5 °/s", out));
  }

  TEST_CASE("testo nullptr -> payload con il solo primo byte") {
    uint8_t out[MAX_FRAME];
    CHECK(encodeLog(LogLevel::Info, nullptr, out) ==
          OVERHEAD + 1);
    CHECK(out[1] == 1);
  }

  TEST_CASE("testo troppo lungo: tagliato a 254 byte, il frame è valido") {
    string text(300, 'a');
    uint8_t out[MAX_FRAME];
    size_t length = encodeLog(LogLevel::Debug, text.c_str(), out);
    CHECK(length == MAX_FRAME);
    CHECK(out[1] == 255);

    FrameParser parser;
    CHECK(feedAll(parser, out, length) == 1);
    CHECK(parser.getLength() == 255);
  }

  TEST_CASE("il taglio non spezza un carattere UTF-8") {
    // 253 'a' + "°" (C2 B0) = 255 byte: il ° sta a cavallo del limite di 254,
    // quindi va tolto tutto, non solo il secondo byte.
    string text = string(253, 'a') + "°";
    uint8_t out[MAX_FRAME];
    encodeLog(LogLevel::Debug, text.c_str(), out);
    CHECK(out[1] == 1 + 253);
    CHECK(out[3 + 1 + 252] == 'a');
  }
}

TEST_SUITE("parser") {
  TEST_CASE("riconosce tutti i vettori, sull'ultimo byte") {
    for (const Vector &v : VECTORS) {
      CAPTURE(v.name);
      uint8_t frame[MAX_FRAME];
      size_t length = fromHex(v.hex, frame);

      FrameParser parser;
      for (size_t i = 0; i + 1 < length; i++)
        CHECK_FALSE(parser.feed(frame[i]));
      CHECK(parser.feed(frame[length - 1]));

      CHECK(parser.getType() == frame[2]);
      CHECK(parser.getLength() == frame[1]);
      CHECK(memcmp(parser.getPayload(), frame + 3, frame[1]) == 0);
    }
  }

  TEST_CASE("testo prima del frame viene ignorato") {
    const char *text = "Accel [g]: x=0.00\nCH: 992 992\n";
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("status", frame);

    FrameParser parser;
    CHECK(feedAll(parser, reinterpret_cast<const uint8_t *>(text),
                  strlen(text)) == 0);
    CHECK(feedAll(parser, frame, length) == 1);
    CHECK(parser.getType() == STATUS);
  }

  TEST_CASE("CRC sbagliato: frame scartato, quello dopo arriva") {
    uint8_t bad[MAX_FRAME];
    size_t badLength = vectorBytes("imu", bad);
    bad[10] ^= 0x01; // un bit cambiato nel payload

    uint8_t good[MAX_FRAME];
    size_t goodLength = vectorBytes("hello_v1", good);

    FrameParser parser;
    CHECK(feedAll(parser, bad, badLength) == 0);
    CHECK(feedAll(parser, good, goodLength) == 1);
    CHECK(parser.getType() == HELLO);
  }

  TEST_CASE("frame attaccati uno all'altro") {
    uint8_t stream[2 * MAX_FRAME];
    size_t length = vectorBytes("rc", stream);
    length += vectorBytes("status", stream + length);
    length += vectorBytes("log_warning", stream + length);

    FrameParser parser;
    CHECK(feedAll(parser, stream, length) == 3);
    CHECK(parser.getType() == LOG);
  }

  TEST_CASE("payload vuoto e tipo sconosciuto passano") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("empty_payload_type_7f", frame);

    FrameParser parser;
    CHECK(feedAll(parser, frame, length) == 1);
    CHECK(parser.getType() == 0x7F);
    CHECK(parser.getLength() == 0);
  }
}

TEST_SUITE("decodifica") {
  TEST_CASE("HELLO dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("hello_v1", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    uint8_t version = 0;
    CHECK(decodeHello(parser.getPayload(), parser.getLength(), version));
    CHECK(version == 1);
  }

  TEST_CASE("SET_STREAMS dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("set_streams_100_50", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    SetStreamsMsg msg{};
    CHECK(decodeSetStreams(parser.getPayload(), parser.getLength(), msg));
    CHECK(msg.imuHz == 100);
    CHECK(msg.rcHz == 50);
  }

  TEST_CASE("SET_ALIGNMENT dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("set_alignment_3", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    uint8_t alignment = 0;
    CHECK(decodeSetAlignment(parser.getPayload(), parser.getLength(),
                             alignment));
    CHECK(alignment == 3);

    const uint8_t two[2] = {1, 2};
    CHECK_FALSE(decodeSetAlignment(two, 0, alignment));
    CHECK_FALSE(decodeSetAlignment(two, 2, alignment));
  }

  TEST_CASE("SET_DEADBAND dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("set_deadband_5_10", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    DeadbandMsg msg{0, 0};
    CHECK(decodeSetDeadband(parser.getPayload(), parser.getLength(), msg));
    CHECK(msg.deadband == 5);
    CHECK(msg.yawDeadband == 10);

    const uint8_t three[3] = {1, 2, 3};
    CHECK_FALSE(decodeSetDeadband(three, 1, msg));
    CHECK_FALSE(decodeSetDeadband(three, 3, msg));
  }

  TEST_CASE("SET_MOTOR_DIRECTION dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("set_motor_direction_1_reversed", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    MotorDirectionMsg msg{0, 0};
    CHECK(decodeSetMotorDirection(parser.getPayload(), parser.getLength(),
                                  msg));
    CHECK(msg.motor == 1);
    CHECK(msg.reversed == 1);

    const uint8_t three[3] = {1, 2, 3};
    CHECK_FALSE(decodeSetMotorDirection(three, 1, msg));
    CHECK_FALSE(decodeSetMotorDirection(three, 3, msg));
  }

  TEST_CASE("SET_TUNING dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("set_tuning", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    TuningMsg msg{};
    CHECK(decodeSetTuning(parser.getPayload(), parser.getLength(), msg));
    // Valori esatti in float: si possono confrontare con ==.
    CHECK(msg.roll.p == 1.5f);
    CHECK(msg.roll.i == 20.0f);
    CHECK(msg.roll.d == 0.015625f);
    CHECK(msg.roll.rate == 670);
    CHECK(msg.pitch.p == 1.75f);
    CHECK(msg.pitch.i == 21.0f);
    CHECK(msg.pitch.d == 0.0234375f);
    CHECK(msg.pitch.rate == 600);
    CHECK(msg.yaw.p == 1.5f);
    CHECK(msg.yaw.i == 20.0f);
    CHECK(msg.yaw.d == 0.0f);
    CHECK(msg.yaw.rate == 400);

    const uint8_t buffer[43] = {};
    CHECK_FALSE(decodeSetTuning(buffer, 41, msg));
    CHECK_FALSE(decodeSetTuning(buffer, 43, msg));
  }

  TEST_CASE("isValidTuning: P fino a 10, I a 100, D a 0.2, rate a 2000") {
    const AxisTuningMsg ok{1.5f, 20.0f, 0.015625f, 670};
    const AxisTuningMsg top{MAX_P, MAX_I, MAX_D, MAX_RATE};
    const AxisTuningMsg zero{0.0f, 0.0f, 0.0f, 0};
    CHECK(isValidTuning(TUNING));
    CHECK(isValidTuning({top, zero, top}));

    const AxisTuningMsg wrong[] = {
        {10.01f, 20.0f, 0.015625f, 670}, {1.5f, 100.1f, 0.015625f, 670},
        {1.5f, 20.0f, 0.201f, 670},      {1.5f, 20.0f, 0.015625f, 2001},
        {-0.01f, 20.0f, 0.015625f, 670}, {1.5f, -1.0f, 0.015625f, 670},
        {1.5f, 20.0f, NAN, 670},         {INFINITY, 20.0f, 0.015625f, 670},
    };
    for (const AxisTuningMsg &axis : wrong) {
      CHECK_FALSE(isValidTuning({ok, axis, ok}));
    }
  }

  TEST_CASE("SET_CHANNEL_MAP dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("set_channel_map_taer", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    ChannelMapMsg msg{};
    CHECK(decodeSetChannelMap(parser.getPayload(), parser.getLength(),
                              msg));
    CHECK(msg.roll == 1);
    CHECK(msg.pitch == 2);
    CHECK(msg.throttle == 0);
    CHECK(msg.yaw == 3);
    CHECK(msg.arm == 4);
    CHECK(msg.record == 5);

    const uint8_t seven[7] = {0, 1, 2, 3, 4, 5, 6};
    CHECK_FALSE(decodeSetChannelMap(seven, 5, msg));
    CHECK_FALSE(decodeSetChannelMap(seven, 7, msg));
  }

  TEST_CASE("mappa canali valida solo con canali esistenti e diversi") {
    CHECK(isValidChannelMap({0, 1, 2, 3, 4, 5}));
    CHECK(isValidChannelMap({1, 2, 0, 3, 15, 14}));
    CHECK_FALSE(isValidChannelMap({0, 1, 2, 3, 0, 5}));
    CHECK_FALSE(isValidChannelMap({0, 1, 2, 2, 4, 5}));
    CHECK_FALSE(isValidChannelMap({0, 1, 2, 3, 4, 4}));
    CHECK_FALSE(isValidChannelMap({0, 1, 2, 3, 16, 5}));
    CHECK_FALSE(isValidChannelMap({0, 1, 2, 3, 4, 16}));
  }

  TEST_CASE("BLACKBOX_READ dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("blackbox_read", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    BlackboxReadMsg msg{};
    CHECK(decodeBlackboxRead(parser.getPayload(), parser.getLength(), msg));
    CHECK(msg.id == 7);
    CHECK(msg.first == 100);
    CHECK(msg.count == 250);

    CHECK_FALSE(decodeBlackboxRead(frame + 3, 5, msg));
    CHECK_FALSE(decodeBlackboxRead(frame + 3, 7, msg));
  }

  TEST_CASE("CALIBRATE_GYRO dal frame di riferimento") {
    uint8_t frame[MAX_FRAME];
    size_t length = vectorBytes("calibrate_gyro", frame);
    FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    CHECK(parser.getType() == CALIBRATE_GYRO);
    CHECK(decodeCalibrateGyro(parser.getPayload(), parser.getLength()));
    CHECK_FALSE(decodeCalibrateGyro(frame + 3, 1));
  }

  TEST_CASE("lunghezza sbagliata -> false") {
    const uint8_t payload[5] = {1, 2, 3, 4, 5};
    uint8_t version = 0;
    SetStreamsMsg msg{};
    CHECK_FALSE(decodeHello(payload, 0, version));
    CHECK_FALSE(decodeHello(payload, 2, version));
    CHECK_FALSE(decodeSetStreams(payload, 3, msg));
    CHECK_FALSE(decodeSetStreams(payload, 5, msg));
  }
}

// ---------- sessione ----------

namespace {

// Passa un frame di riferimento alla sessione, come farebbe Link.
Session::Reply deliver(Session &session, const char *name,
                       uint32_t nowUs) {
  uint8_t frame[MAX_FRAME];
  size_t length = vectorBytes(name, frame);
  REQUIRE(length > 0);
  return session.handleFrame(frame[2], frame + 3, frame[1], nowUs);
}

void sendSetStreams(Session &session, uint16_t imuHz, uint16_t rcHz,
                    uint32_t nowUs) {
  uint8_t frame[MAX_FRAME];
  encodeSetStreams({imuHz, rcHz}, frame);
  session.handleFrame(frame[2], frame + 3, frame[1], nowUs);
}

} // namespace

TEST_SUITE("sessione") {
  TEST_CASE("all'avvio nessuno è collegato e non si manda niente") {
    Session session;
    session.update(5000000);
    CHECK_FALSE(session.isConnected());
    CHECK(session.getImuHz() == 0);
    CHECK(session.getRcHz() == 0);
  }

  TEST_CASE("HELLO collega e chiede di rispondere con INFO") {
    Session session;
    CHECK(deliver(session, "hello_v1", 1000) == Session::Reply::Info);
    CHECK(session.isConnected());
  }

  TEST_CASE("HELLO con lunghezza sbagliata viene ignorato") {
    Session session;
    const uint8_t payload[2] = {1, 0};
    CHECK(session.handleFrame(HELLO, payload, 2, 1000) ==
          Session::Reply::None);
    CHECK_FALSE(session.isConnected());
  }

  TEST_CASE("SET_STREAMS senza HELLO viene ignorato") {
    Session session;
    sendSetStreams(session, 100, 50, 1000);
    CHECK(session.getImuHz() == 0);
    CHECK(session.getRcHz() == 0);
  }

  TEST_CASE("SET_STREAMS dopo HELLO imposta le frequenze") {
    Session session;
    deliver(session, "hello_v1", 1000);
    CHECK(deliver(session, "set_streams_100_50", 2000) ==
          Session::Reply::None);
    CHECK(session.getImuHz() == 100);
    CHECK(session.getRcHz() == 50);
  }

  TEST_CASE("frequenze oltre il massimo vengono limitate") {
    Session session;
    deliver(session, "hello_v1", 1000);
    sendSetStreams(session, 5000, 400, 2000);
    CHECK(session.getImuHz() == MAX_IMU_HZ);
    CHECK(session.getRcHz() == MAX_RC_HZ);
  }

  TEST_CASE("senza HELLO per 3 secondi si scollega e azzera le frequenze") {
    Session session;
    deliver(session, "hello_v1", 1000000);
    deliver(session, "set_streams_100_50", 1000000);

    session.update(1000000 + Session::TIMEOUT_US - 1);
    CHECK(session.isConnected());

    session.update(1000000 + Session::TIMEOUT_US);
    CHECK_FALSE(session.isConnected());
    CHECK(session.getImuHz() == 0);
    CHECK(session.getRcHz() == 0);
  }

  TEST_CASE("ogni HELLO sposta in avanti il timeout") {
    Session session;
    deliver(session, "hello_v1", 0);
    deliver(session, "hello_v1", 2000000);
    session.update(4000000); // 4 s dal primo, 2 s dall'ultimo
    CHECK(session.isConnected());
  }

  TEST_CASE("il timeout funziona anche quando micros() riparte da zero") {
    Session session;
    deliver(session, "hello_v1", 0xFFFFFF00u);
    session.update(1000000); // ~1 s dopo, oltre lo zero
    CHECK(session.isConnected());
    session.update(0xFFFFFF00u + Session::TIMEOUT_US);
    CHECK_FALSE(session.isConnected());
  }

  TEST_CASE("tipi sconosciuti o diretti al PC non cambiano niente") {
    Session session;
    CHECK(deliver(session, "empty_payload_type_7f", 1000) ==
          Session::Reply::None);
    CHECK(deliver(session, "status", 1000) == Session::Reply::None);
    CHECK_FALSE(session.isConnected());
  }

  TEST_CASE("SET_ALIGNMENT senza HELLO viene ignorato") {
    Session session;
    deliver(session, "set_alignment_3", 1000);
    uint8_t alignment = 0;
    CHECK_FALSE(session.takeAlignment(alignment));
  }

  TEST_CASE("SET_ALIGNMENT dopo HELLO si ritira una volta sola") {
    Session session;
    deliver(session, "hello_v1", 1000);
    CHECK(deliver(session, "set_alignment_3", 2000) ==
          Session::Reply::None);

    uint8_t alignment = 0;
    CHECK(session.takeAlignment(alignment));
    CHECK(alignment == 3);
    CHECK_FALSE(session.takeAlignment(alignment));
  }

  TEST_CASE("SET_ALIGNMENT fuori scala viene ignorato") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_alignment_8", 2000);
    uint8_t alignment = 0;
    CHECK_FALSE(session.takeAlignment(alignment));
  }

  TEST_CASE("SET_DEADBAND senza HELLO viene ignorato") {
    Session session;
    deliver(session, "set_deadband_5_10", 1000);
    DeadbandMsg msg{0, 0};
    CHECK_FALSE(session.takeDeadband(msg));
  }

  TEST_CASE("SET_DEADBAND dopo HELLO si ritira una volta sola") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_deadband_5_10", 2000);

    DeadbandMsg msg{0, 0};
    CHECK(session.takeDeadband(msg));
    CHECK(msg.deadband == 5);
    CHECK(msg.yawDeadband == 10);
    CHECK_FALSE(session.takeDeadband(msg));
  }

  TEST_CASE("SET_DEADBAND fuori scala viene ignorato") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_deadband_101", 2000);
    DeadbandMsg msg{0, 0};
    CHECK_FALSE(session.takeDeadband(msg));
  }

  TEST_CASE("SET_MOTOR_DIRECTION senza HELLO viene ignorato") {
    Session session;
    deliver(session, "set_motor_direction_1_reversed", 1000);
    MotorDirectionMsg msg{0, 0};
    CHECK_FALSE(session.takeMotorDirection(msg));
  }

  TEST_CASE("SET_MOTOR_DIRECTION dopo HELLO si ritira una volta sola") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_motor_direction_1_reversed", 2000);

    MotorDirectionMsg msg{0, 0};
    CHECK(session.takeMotorDirection(msg));
    CHECK(msg.motor == 1);
    CHECK(msg.reversed == 1);
    CHECK_FALSE(session.takeMotorDirection(msg));
  }

  TEST_CASE("SET_MOTOR_DIRECTION fuori scala viene ignorato") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_motor_direction_4", 2000);
    deliver(session, "set_motor_direction_reversed_2", 3000);
    MotorDirectionMsg msg{0, 0};
    CHECK_FALSE(session.takeMotorDirection(msg));
  }

  TEST_CASE("SET_TUNING senza HELLO viene ignorato") {
    Session session;
    deliver(session, "set_tuning", 1000);
    TuningMsg msg{};
    CHECK_FALSE(session.takeTuning(msg));
  }

  TEST_CASE("SET_TUNING dopo HELLO si ritira una volta sola") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_tuning", 2000);

    TuningMsg msg{};
    CHECK(session.takeTuning(msg));
    CHECK(msg.pitch.p == 1.75f);
    CHECK(msg.yaw.rate == 400);
    CHECK_FALSE(session.takeTuning(msg));
  }

  TEST_CASE("SET_TUNING fuori scala viene ignorato") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_tuning_p_11", 2000);
    deliver(session, "set_tuning_d_nan", 3000);
    deliver(session, "set_tuning_rate_2001", 4000);
    TuningMsg msg{};
    CHECK_FALSE(session.takeTuning(msg));
  }

  TEST_CASE("SET_CHANNEL_MAP senza HELLO viene ignorato") {
    Session session;
    deliver(session, "set_channel_map_taer", 1000);
    ChannelMapMsg msg{};
    CHECK_FALSE(session.takeChannelMap(msg));
  }

  TEST_CASE("SET_CHANNEL_MAP dopo HELLO si ritira una volta sola") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_channel_map_taer", 2000);

    ChannelMapMsg msg{};
    CHECK(session.takeChannelMap(msg));
    CHECK(msg.throttle == 0);
    CHECK(msg.arm == 4);
    CHECK(msg.record == 5);
    CHECK_FALSE(session.takeChannelMap(msg));
  }

  TEST_CASE("SET_CHANNEL_MAP non valido viene ignorato") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_channel_map_duplicate", 2000);
    deliver(session, "set_channel_map_16", 3000);
    ChannelMapMsg msg{};
    CHECK_FALSE(session.takeChannelMap(msg));
  }

  TEST_CASE("CALIBRATE_GYRO senza HELLO viene ignorato") {
    Session session;
    deliver(session, "calibrate_gyro", 1000);
    CHECK_FALSE(session.takeGyroCalibration());
  }

  TEST_CASE("CALIBRATE_GYRO dopo HELLO si ritira una volta sola") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "calibrate_gyro", 2000);

    CHECK(session.takeGyroCalibration());
    CHECK_FALSE(session.takeGyroCalibration());
  }

  TEST_CASE("CALIBRATE_GYRO con un byte di troppo viene ignorato") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "calibrate_gyro_1_byte", 2000);
    CHECK_FALSE(session.takeGyroCalibration());
  }

  TEST_CASE("BLACKBOX_READ senza HELLO viene ignorato") {
    Session session;
    deliver(session, "blackbox_read", 1000);
    BlackboxReadMsg msg{};
    CHECK_FALSE(session.takeBlackboxRead(msg));
  }

  TEST_CASE("BLACKBOX_READ dopo HELLO si ritira una volta sola") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "blackbox_read", 2000);

    BlackboxReadMsg msg{};
    CHECK(session.takeBlackboxRead(msg));
    CHECK(msg.first == 100);
    CHECK(msg.count == 250);
    CHECK_FALSE(session.takeBlackboxRead(msg));
  }

  TEST_CASE("BLACKBOX_READ di zero campioni viene ignorato") {
    Session session;
    deliver(session, "hello_v1", 1000);

    uint8_t frame[MAX_FRAME];
    encodeBlackboxRead({7, 100, 0}, frame);
    session.handleFrame(frame[2], frame + 3, frame[1], 2000);

    BlackboxReadMsg msg{};
    CHECK_FALSE(session.takeBlackboxRead(msg));
  }

  TEST_CASE("BLACKBOX_READ si dimentica se l'interfaccia sparisce") {
    Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "blackbox_read", 2000);
    session.update(1000 + Session::TIMEOUT_US);

    BlackboxReadMsg msg{};
    CHECK_FALSE(session.takeBlackboxRead(msg));
  }
}
