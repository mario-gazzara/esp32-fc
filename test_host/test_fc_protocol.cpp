// Test doctest della libreria fc_protocol, da eseguire e debuggare in locale:
// `make -C test_host test` oppure la config VS Code
// "Debug host tests fc_protocol (doctest)". Stessi casi dei test Unity in
// test/test_fc_protocol.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstring>
#include <string>

#include "fc_protocol.h"
#include "fc_session.h"
#include "fc_protocol_vectors.h"

using namespace fcp_test;

namespace {

// Confronta il frame prodotto dall'encoder con il vettore di riferimento.
void checkMatchesVector(const char *name, const uint8_t *frame, size_t length) {
  uint8_t expected[fcp::MAX_FRAME];
  size_t expectedLength = vectorBytes(name, expected);
  REQUIRE(expectedLength > 0);
  REQUIRE(length == expectedLength);
  CHECK(memcmp(frame, expected, length) == 0);
}

// Passa tutti i byte al parser e conta quanti frame validi ha trovato.
int feedAll(fcp::FrameParser &parser, const uint8_t *data, size_t length) {
  int frames = 0;
  for (size_t i = 0; i < length; i++)
    if (parser.feed(data[i]))
      frames++;
  return frames;
}

} // namespace

TEST_SUITE("crc8") {
  TEST_CASE("vettore standard CRC-8/DVB-S2: '123456789' -> 0xBC") {
    const uint8_t msg[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(fcp::computeCrc8(msg, sizeof(msg)) == 0xBC);
  }
}

TEST_SUITE("codifica") {
  TEST_CASE("HELLO") {
    uint8_t out[fcp::MAX_FRAME];
    checkMatchesVector("hello_v1", out, fcp::encodeHello(1, out));
  }

  TEST_CASE("SET_STREAMS") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::SetStreamsMsg msg{100, 50};
    checkMatchesVector("set_streams_100_50", out,
                       fcp::encodeSetStreams(msg, out));
  }

  TEST_CASE("SET_ALIGNMENT") {
    uint8_t out[fcp::MAX_FRAME];
    checkMatchesVector("set_alignment_3", out,
                       fcp::encodeSetAlignment(3, out));
  }

  TEST_CASE("SET_DEADBAND") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::DeadbandMsg msg{5, 10};
    checkMatchesVector("set_deadband_5_10", out,
                       fcp::encodeSetDeadband(msg, out));
  }

  TEST_CASE("SET_CHANNEL_MAP") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::ChannelMapMsg msg{1, 2, 0, 3, 4};
    checkMatchesVector("set_channel_map_taer", out,
                       fcp::encodeSetChannelMap(msg, out));
  }

  TEST_CASE("CONFIG") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::ConfigMsg msg{3, 5, 10, {0, 1, 2, 3, 4}};
    checkMatchesVector("config_3_5_10_aetr", out,
                       fcp::encodeConfig(msg, out));
  }

  TEST_CASE("INFO") {
    uint8_t out[fcp::MAX_FRAME];
    checkMatchesVector("info_v1", out, fcp::encodeInfo(1, "esp32-fc", out));
  }

  TEST_CASE("IMU") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::ImuMsg msg{123456, 0.0f, -0.5f, 1.0f, 10.0f, -2.5f, 0.25f};
    checkMatchesVector("imu", out, fcp::encodeImu(msg, out));
  }

  TEST_CASE("RC") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::RcMsg msg{};
    msg.timeUs = 1000000;
    memcpy(msg.channels, RC_CHANNELS, sizeof(msg.channels));
    msg.framesPerSecond = 150;
    checkMatchesVector("rc", out, fcp::encodeRc(msg, out));
  }

  TEST_CASE("STATUS") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::StatusMsg msg{1000, 3, 420, 61000};
    checkMatchesVector("status", out, fcp::encodeStatus(msg, out));
  }

  TEST_CASE("BATTERY") {
    uint8_t out[fcp::MAX_FRAME];
    fcp::BatteryMsg msg{24350, 2213};
    checkMatchesVector("battery", out, fcp::encodeBattery(msg, out));
  }

  TEST_CASE("LOG con un carattere UTF-8 di 2 byte") {
    uint8_t out[fcp::MAX_FRAME];
    checkMatchesVector(
        "log_warning", out,
        fcp::encodeLog(fcp::LogLevel::Warning, "gyro 0.5 °/s", out));
  }

  TEST_CASE("testo nullptr -> payload con il solo primo byte") {
    uint8_t out[fcp::MAX_FRAME];
    CHECK(fcp::encodeLog(fcp::LogLevel::Info, nullptr, out) ==
          fcp::OVERHEAD + 1);
    CHECK(out[1] == 1);
  }

  TEST_CASE("testo troppo lungo: tagliato a 254 byte, il frame è valido") {
    std::string text(300, 'a');
    uint8_t out[fcp::MAX_FRAME];
    size_t length = fcp::encodeLog(fcp::LogLevel::Debug, text.c_str(), out);
    CHECK(length == fcp::MAX_FRAME);
    CHECK(out[1] == 255);

    fcp::FrameParser parser;
    CHECK(feedAll(parser, out, length) == 1);
    CHECK(parser.getLength() == 255);
  }

  TEST_CASE("il taglio non spezza un carattere UTF-8") {
    // 253 'a' + "°" (C2 B0) = 255 byte: il ° sta a cavallo del limite di 254,
    // quindi va tolto tutto, non solo il secondo byte.
    std::string text = std::string(253, 'a') + "°";
    uint8_t out[fcp::MAX_FRAME];
    fcp::encodeLog(fcp::LogLevel::Debug, text.c_str(), out);
    CHECK(out[1] == 1 + 253);
    CHECK(out[3 + 1 + 252] == 'a');
  }
}

TEST_SUITE("parser") {
  TEST_CASE("riconosce tutti i vettori, sull'ultimo byte") {
    for (const Vector &v : VECTORS) {
      CAPTURE(v.name);
      uint8_t frame[fcp::MAX_FRAME];
      size_t length = fromHex(v.hex, frame);

      fcp::FrameParser parser;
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
    uint8_t frame[fcp::MAX_FRAME];
    size_t length = vectorBytes("status", frame);

    fcp::FrameParser parser;
    CHECK(feedAll(parser, reinterpret_cast<const uint8_t *>(text),
                  strlen(text)) == 0);
    CHECK(feedAll(parser, frame, length) == 1);
    CHECK(parser.getType() == fcp::STATUS);
  }

  TEST_CASE("CRC sbagliato: frame scartato, quello dopo arriva") {
    uint8_t bad[fcp::MAX_FRAME];
    size_t badLength = vectorBytes("imu", bad);
    bad[10] ^= 0x01; // un bit cambiato nel payload

    uint8_t good[fcp::MAX_FRAME];
    size_t goodLength = vectorBytes("hello_v1", good);

    fcp::FrameParser parser;
    CHECK(feedAll(parser, bad, badLength) == 0);
    CHECK(feedAll(parser, good, goodLength) == 1);
    CHECK(parser.getType() == fcp::HELLO);
  }

  TEST_CASE("frame attaccati uno all'altro") {
    uint8_t stream[2 * fcp::MAX_FRAME];
    size_t length = vectorBytes("rc", stream);
    length += vectorBytes("status", stream + length);
    length += vectorBytes("log_warning", stream + length);

    fcp::FrameParser parser;
    CHECK(feedAll(parser, stream, length) == 3);
    CHECK(parser.getType() == fcp::LOG);
  }

  TEST_CASE("payload vuoto e tipo sconosciuto passano") {
    uint8_t frame[fcp::MAX_FRAME];
    size_t length = vectorBytes("empty_payload_type_7f", frame);

    fcp::FrameParser parser;
    CHECK(feedAll(parser, frame, length) == 1);
    CHECK(parser.getType() == 0x7F);
    CHECK(parser.getLength() == 0);
  }
}

TEST_SUITE("decodifica") {
  TEST_CASE("HELLO dal frame di riferimento") {
    uint8_t frame[fcp::MAX_FRAME];
    size_t length = vectorBytes("hello_v1", frame);
    fcp::FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    uint8_t version = 0;
    CHECK(fcp::decodeHello(parser.getPayload(), parser.getLength(), version));
    CHECK(version == 1);
  }

  TEST_CASE("SET_STREAMS dal frame di riferimento") {
    uint8_t frame[fcp::MAX_FRAME];
    size_t length = vectorBytes("set_streams_100_50", frame);
    fcp::FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    fcp::SetStreamsMsg msg{};
    CHECK(fcp::decodeSetStreams(parser.getPayload(), parser.getLength(), msg));
    CHECK(msg.imuHz == 100);
    CHECK(msg.rcHz == 50);
  }

  TEST_CASE("SET_ALIGNMENT dal frame di riferimento") {
    uint8_t frame[fcp::MAX_FRAME];
    size_t length = vectorBytes("set_alignment_3", frame);
    fcp::FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    uint8_t alignment = 0;
    CHECK(fcp::decodeSetAlignment(parser.getPayload(), parser.getLength(),
                                  alignment));
    CHECK(alignment == 3);

    const uint8_t two[2] = {1, 2};
    CHECK_FALSE(fcp::decodeSetAlignment(two, 0, alignment));
    CHECK_FALSE(fcp::decodeSetAlignment(two, 2, alignment));
  }

  TEST_CASE("SET_DEADBAND dal frame di riferimento") {
    uint8_t frame[fcp::MAX_FRAME];
    size_t length = vectorBytes("set_deadband_5_10", frame);
    fcp::FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    fcp::DeadbandMsg msg{0, 0};
    CHECK(fcp::decodeSetDeadband(parser.getPayload(), parser.getLength(), msg));
    CHECK(msg.deadband == 5);
    CHECK(msg.yawDeadband == 10);

    const uint8_t three[3] = {1, 2, 3};
    CHECK_FALSE(fcp::decodeSetDeadband(three, 1, msg));
    CHECK_FALSE(fcp::decodeSetDeadband(three, 3, msg));
  }

  TEST_CASE("SET_CHANNEL_MAP dal frame di riferimento") {
    uint8_t frame[fcp::MAX_FRAME];
    size_t length = vectorBytes("set_channel_map_taer", frame);
    fcp::FrameParser parser;
    REQUIRE(feedAll(parser, frame, length) == 1);

    fcp::ChannelMapMsg msg{};
    CHECK(fcp::decodeSetChannelMap(parser.getPayload(), parser.getLength(),
                                   msg));
    CHECK(msg.roll == 1);
    CHECK(msg.pitch == 2);
    CHECK(msg.throttle == 0);
    CHECK(msg.yaw == 3);
    CHECK(msg.arm == 4);

    const uint8_t six[6] = {0, 1, 2, 3, 4, 5};
    CHECK_FALSE(fcp::decodeSetChannelMap(six, 4, msg));
    CHECK_FALSE(fcp::decodeSetChannelMap(six, 6, msg));
  }

  TEST_CASE("mappa canali valida solo con canali esistenti e diversi") {
    CHECK(fcp::isValidChannelMap({0, 1, 2, 3, 4}));
    CHECK(fcp::isValidChannelMap({1, 2, 0, 3, 15}));
    CHECK_FALSE(fcp::isValidChannelMap({0, 1, 2, 3, 0}));
    CHECK_FALSE(fcp::isValidChannelMap({0, 1, 2, 2, 4}));
    CHECK_FALSE(fcp::isValidChannelMap({0, 1, 2, 3, 16}));
  }

  TEST_CASE("lunghezza sbagliata -> false") {
    const uint8_t payload[5] = {1, 2, 3, 4, 5};
    uint8_t version = 0;
    fcp::SetStreamsMsg msg{};
    CHECK_FALSE(fcp::decodeHello(payload, 0, version));
    CHECK_FALSE(fcp::decodeHello(payload, 2, version));
    CHECK_FALSE(fcp::decodeSetStreams(payload, 3, msg));
    CHECK_FALSE(fcp::decodeSetStreams(payload, 5, msg));
  }
}

// ---------- sessione ----------

namespace {

// Passa un frame di riferimento alla sessione, come farebbe Link.
fcp::Session::Reply deliver(fcp::Session &session, const char *name,
                            uint32_t nowUs) {
  uint8_t frame[fcp::MAX_FRAME];
  size_t length = vectorBytes(name, frame);
  REQUIRE(length > 0);
  return session.handleFrame(frame[2], frame + 3, frame[1], nowUs);
}

void sendSetStreams(fcp::Session &session, uint16_t imuHz, uint16_t rcHz,
                    uint32_t nowUs) {
  uint8_t frame[fcp::MAX_FRAME];
  fcp::encodeSetStreams({imuHz, rcHz}, frame);
  session.handleFrame(frame[2], frame + 3, frame[1], nowUs);
}

} // namespace

TEST_SUITE("sessione") {
  TEST_CASE("all'avvio nessuno è collegato e non si manda niente") {
    fcp::Session session;
    session.update(5000000);
    CHECK_FALSE(session.isConnected());
    CHECK(session.getImuHz() == 0);
    CHECK(session.getRcHz() == 0);
  }

  TEST_CASE("HELLO collega e chiede di rispondere con INFO") {
    fcp::Session session;
    CHECK(deliver(session, "hello_v1", 1000) == fcp::Session::Reply::Info);
    CHECK(session.isConnected());
  }

  TEST_CASE("HELLO con lunghezza sbagliata viene ignorato") {
    fcp::Session session;
    const uint8_t payload[2] = {1, 0};
    CHECK(session.handleFrame(fcp::HELLO, payload, 2, 1000) ==
          fcp::Session::Reply::None);
    CHECK_FALSE(session.isConnected());
  }

  TEST_CASE("SET_STREAMS senza HELLO viene ignorato") {
    fcp::Session session;
    sendSetStreams(session, 100, 50, 1000);
    CHECK(session.getImuHz() == 0);
    CHECK(session.getRcHz() == 0);
  }

  TEST_CASE("SET_STREAMS dopo HELLO imposta le frequenze") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    CHECK(deliver(session, "set_streams_100_50", 2000) ==
          fcp::Session::Reply::None);
    CHECK(session.getImuHz() == 100);
    CHECK(session.getRcHz() == 50);
  }

  TEST_CASE("frequenze oltre il massimo vengono limitate") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    sendSetStreams(session, 5000, 400, 2000);
    CHECK(session.getImuHz() == fcp::MAX_IMU_HZ);
    CHECK(session.getRcHz() == fcp::MAX_RC_HZ);
  }

  TEST_CASE("senza HELLO per 3 secondi si scollega e azzera le frequenze") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000000);
    deliver(session, "set_streams_100_50", 1000000);

    session.update(1000000 + fcp::Session::TIMEOUT_US - 1);
    CHECK(session.isConnected());

    session.update(1000000 + fcp::Session::TIMEOUT_US);
    CHECK_FALSE(session.isConnected());
    CHECK(session.getImuHz() == 0);
    CHECK(session.getRcHz() == 0);
  }

  TEST_CASE("ogni HELLO sposta in avanti il timeout") {
    fcp::Session session;
    deliver(session, "hello_v1", 0);
    deliver(session, "hello_v1", 2000000);
    session.update(4000000); // 4 s dal primo, 2 s dall'ultimo
    CHECK(session.isConnected());
  }

  TEST_CASE("il timeout funziona anche quando micros() riparte da zero") {
    fcp::Session session;
    deliver(session, "hello_v1", 0xFFFFFF00u);
    session.update(1000000); // ~1 s dopo, oltre lo zero
    CHECK(session.isConnected());
    session.update(0xFFFFFF00u + fcp::Session::TIMEOUT_US);
    CHECK_FALSE(session.isConnected());
  }

  TEST_CASE("tipi sconosciuti o diretti al PC non cambiano niente") {
    fcp::Session session;
    CHECK(deliver(session, "empty_payload_type_7f", 1000) ==
          fcp::Session::Reply::None);
    CHECK(deliver(session, "status", 1000) == fcp::Session::Reply::None);
    CHECK_FALSE(session.isConnected());
  }

  TEST_CASE("SET_ALIGNMENT senza HELLO viene ignorato") {
    fcp::Session session;
    deliver(session, "set_alignment_3", 1000);
    uint8_t alignment = 0;
    CHECK_FALSE(session.takeAlignment(alignment));
  }

  TEST_CASE("SET_ALIGNMENT dopo HELLO si ritira una volta sola") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    CHECK(deliver(session, "set_alignment_3", 2000) ==
          fcp::Session::Reply::None);

    uint8_t alignment = 0;
    CHECK(session.takeAlignment(alignment));
    CHECK(alignment == 3);
    CHECK_FALSE(session.takeAlignment(alignment));
  }

  TEST_CASE("SET_ALIGNMENT fuori scala viene ignorato") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_alignment_8", 2000);
    uint8_t alignment = 0;
    CHECK_FALSE(session.takeAlignment(alignment));
  }

  TEST_CASE("SET_DEADBAND senza HELLO viene ignorato") {
    fcp::Session session;
    deliver(session, "set_deadband_5_10", 1000);
    fcp::DeadbandMsg msg{0, 0};
    CHECK_FALSE(session.takeDeadband(msg));
  }

  TEST_CASE("SET_DEADBAND dopo HELLO si ritira una volta sola") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_deadband_5_10", 2000);

    fcp::DeadbandMsg msg{0, 0};
    CHECK(session.takeDeadband(msg));
    CHECK(msg.deadband == 5);
    CHECK(msg.yawDeadband == 10);
    CHECK_FALSE(session.takeDeadband(msg));
  }

  TEST_CASE("SET_DEADBAND fuori scala viene ignorato") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_deadband_101", 2000);
    fcp::DeadbandMsg msg{0, 0};
    CHECK_FALSE(session.takeDeadband(msg));
  }

  TEST_CASE("SET_CHANNEL_MAP senza HELLO viene ignorato") {
    fcp::Session session;
    deliver(session, "set_channel_map_taer", 1000);
    fcp::ChannelMapMsg msg{};
    CHECK_FALSE(session.takeChannelMap(msg));
  }

  TEST_CASE("SET_CHANNEL_MAP dopo HELLO si ritira una volta sola") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_channel_map_taer", 2000);

    fcp::ChannelMapMsg msg{};
    CHECK(session.takeChannelMap(msg));
    CHECK(msg.throttle == 0);
    CHECK(msg.arm == 4);
    CHECK_FALSE(session.takeChannelMap(msg));
  }

  TEST_CASE("SET_CHANNEL_MAP non valido viene ignorato") {
    fcp::Session session;
    deliver(session, "hello_v1", 1000);
    deliver(session, "set_channel_map_duplicate", 2000);
    deliver(session, "set_channel_map_16", 3000);
    fcp::ChannelMapMsg msg{};
    CHECK_FALSE(session.takeChannelMap(msg));
  }
}
