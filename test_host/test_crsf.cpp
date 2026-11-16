// Test doctest della libreria crsf_parser, pensati per girare e debuggare in
// locale: `make -C test_host test` oppure la config VS Code
// "Debug host tests (doctest)". Stessi casi dei test Unity in test/test_crsf.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "crsf_parser.h"
#include "crsf_utils.h"
#include "crsf_test_packets.h"

using namespace crsf_test;

TEST_SUITE("crc8") {
  TEST_CASE("buffer vuoto -> 0") { CHECK(crsf::computeCrc8(nullptr, 0) == 0x00); }

  TEST_CASE("vettore standard CRC-8/DVB-S2: '123456789' -> 0xBC") {
    const uint8_t msg[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(crsf::computeCrc8(msg, sizeof(msg)) == 0xBC);
  }

  TEST_CASE("un bit cambiato cambia il crc") {
    uint8_t msg[] = {0x16, 0xE0, 0x03, 0x1F, 0x58};
    uint8_t before = crsf::computeCrc8(msg, sizeof(msg));
    msg[2] ^= 0x01;
    CHECK(crsf::computeCrc8(msg, sizeof(msg)) != before);
  }
}

TEST_SUITE("readChannel") {
  TEST_CASE("roundtrip di tutti i 16 canali") {
    uint16_t ch[CHANNELS];
    fillDistinct(ch);
    uint8_t payload[RC_PAYLOAD_LEN];
    packChannels(ch, payload);
    for (int i = 0; i < CHANNELS; i++) {
      CAPTURE(i);
      CHECK(crsf::readChannel(payload, i) == ch[i]);
    }
  }

  TEST_CASE("payload tutto 0xFF -> ogni canale a 0x7FF") {
    uint8_t payload[RC_PAYLOAD_LEN];
    memset(payload, 0xFF, RC_PAYLOAD_LEN);
    for (int i = 0; i < CHANNELS; i++)
      CHECK(crsf::readChannel(payload, i) == 0x7FF);
  }

  TEST_CASE("un canale a fondo scala non sporca i vicini") {
    uint16_t ch[CHANNELS] = {0};
    ch[2] = 0x7FF; // offset 22 bit: cade a cavallo di 3 byte
    uint8_t payload[RC_PAYLOAD_LEN];
    packChannels(ch, payload);
    CHECK(crsf::readChannel(payload, 1) == 0);
    CHECK(crsf::readChannel(payload, 2) == 0x7FF);
    CHECK(crsf::readChannel(payload, 3) == 0);
  }
}

TEST_SUITE("CrsfParser") {
  TEST_CASE("canali a zero prima di ricevere qualcosa") {
    CrsfParser p;
    for (int i = 0; i < CHANNELS; i++)
      CHECK(p.getChannel(i) == 0);
  }

  TEST_CASE("frame RC valido: true solo sull'ultimo byte, canali corretti") {
    uint16_t ch[CHANNELS];
    fillDistinct(ch);
    uint8_t frame[RC_FRAME_LEN];
    int n = buildRcFrame(ch, frame);

    CrsfParser p;
    for (int i = 0; i < n - 1; i++)
      REQUIRE_FALSE(p.feed(frame[i]));
    REQUIRE(p.feed(frame[n - 1]));
    for (int i = 0; i < CHANNELS; i++) {
      CAPTURE(i);
      CHECK(p.getChannel(i) == ch[i]);
    }
  }

  TEST_CASE("crc errato: frame scartato, canali precedenti conservati") {
    uint16_t good[CHANNELS], bad[CHANNELS];
    fillDistinct(good);
    for (auto &v : bad)
      v = CH_MAX;

    uint8_t frame[RC_FRAME_LEN];
    CrsfParser p;
    buildRcFrame(good, frame);
    REQUIRE(feedAll(p, frame, RC_FRAME_LEN) == 1);

    buildRcFrame(bad, frame);
    frame[RC_FRAME_LEN - 1] ^= 0xFF;
    CHECK(feedAll(p, frame, RC_FRAME_LEN) == 0);
    for (int i = 0; i < CHANNELS; i++)
      CHECK(p.getChannel(i) == good[i]);
  }

  TEST_CASE("frame di tipo diverso da RC (link statistics) ignorato") {
    uint8_t payload[10] = {100, 0, 50, 10, 1, 2, 3, 4, 5, 6};
    uint8_t frame[32];
    int n = buildFrame(TYPE_LINK_STATS, payload, sizeof(payload), frame);
    CrsfParser p;
    CHECK(feedAll(p, frame, n) == 0);
  }

  TEST_CASE("rumore prima del sync byte viene saltato") {
    uint16_t ch[CHANNELS];
    fillDistinct(ch);
    uint8_t buf[8 + RC_FRAME_LEN] = {0x00, 0xFF, 0x12, 0x34, 0xC7, 0xC9, 0x16, 0x18};
    buildRcFrame(ch, buf + 8);
    CrsfParser p;
    CHECK(feedAll(p, buf, sizeof(buf)) == 1);
    CHECK(p.getChannel(5) == ch[5]);
  }

  TEST_CASE("lunghezze non valide rimandano in WAIT_SYNC") {
    uint16_t ch[CHANNELS];
    fillDistinct(ch);
    uint8_t frame[RC_FRAME_LEN];
    buildRcFrame(ch, frame);

    for (uint8_t len : {0, 1, 65, 255}) {
      CAPTURE(int(len));
      CrsfParser p;
      CHECK_FALSE(p.feed(SYNC));
      CHECK_FALSE(p.feed(len));
      CHECK(feedAll(p, frame, RC_FRAME_LEN) == 1);
      CHECK(p.getChannel(0) == ch[0]);
    }
  }

  TEST_CASE("due frame consecutivi: vince l'ultimo") {
    uint16_t a[CHANNELS], b[CHANNELS];
    fillDistinct(a);
    for (auto &v : b)
      v = CH_MID;

    uint8_t stream[2 * RC_FRAME_LEN];
    buildRcFrame(a, stream);
    buildRcFrame(b, stream + RC_FRAME_LEN);

    CrsfParser p;
    CHECK(feedAll(p, stream, sizeof(stream)) == 2);
    for (int i = 0; i < CHANNELS; i++)
      CHECK(p.getChannel(i) == CH_MID);
  }

  TEST_CASE("si riaggancia dopo un frame troncato") {
    uint16_t ch[CHANNELS];
    fillDistinct(ch);
    uint8_t frame[RC_FRAME_LEN];
    buildRcFrame(ch, frame);

    CrsfParser p;
    feedAll(p, frame, 12); // troncato
    feedAll(p, frame, RC_FRAME_LEN);
    feedAll(p, frame, RC_FRAME_LEN);
    CHECK(feedAll(p, frame, RC_FRAME_LEN) == 1);
    for (int i = 0; i < CHANNELS; i++)
      CHECK(p.getChannel(i) == ch[i]);
  }
}
