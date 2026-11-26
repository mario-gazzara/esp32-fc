// Test doctest della libreria mpu6500_math, pensati per girare e debuggare in
// locale: `make -C test_host test` oppure la config VS Code
// "Debug host tests mpu6500 (doctest)". Stessi casi dei test Unity in
// test/test_mpu6500.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "mpu6500_math.h"

using namespace mpu6500;

static RawSample rawWithGyro(int16_t x, int16_t y, int16_t z) {
  RawSample raw = {};
  raw.gyro = {x, y, z};
  return raw;
}

TEST_SUITE("decodeSample") {
  TEST_CASE("big-endian, assi nell'ordine giusto") {
    const uint8_t data[SAMPLE_BYTES] = {
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, // accel x, y, z
        0xAA, 0xBB,                         // temperatura
        0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, // gyro x, y, z
    };
    RawSample raw = decodeSample(data);
    CHECK(raw.accel.x == 0x0102);
    CHECK(raw.accel.y == 0x0304);
    CHECK(raw.accel.z == 0x0506);
    CHECK(raw.gyro.x == 0x0708);
    CHECK(raw.gyro.y == 0x090A);
    CHECK(raw.gyro.z == 0x0B0C);
  }

  TEST_CASE("valori negativi in complemento a due") {
    const uint8_t data[SAMPLE_BYTES] = {
        0xFF, 0xFF, // -1
        0x80, 0x00, // -32768, il più negativo
        0x7F, 0xFF, // 32767, il più positivo
        0x00, 0x00, // temperatura
        0xF8, 0x00, // -2048
        0xFF, 0x5C, // -164
        0x00, 0x00, // 0
    };
    RawSample raw = decodeSample(data);
    CHECK(raw.accel.x == -1);
    CHECK(raw.accel.y == -32768);
    CHECK(raw.accel.z == 32767);
    CHECK(raw.gyro.x == -2048);
    CHECK(raw.gyro.y == -164);
    CHECK(raw.gyro.z == 0);
  }

  TEST_CASE("solo gyro: 6 byte da 0x43, come nella misura completa") {
    const uint8_t sample[SAMPLE_BYTES] = {1, 2, 3, 4, 5, 6, 0xAA, 0xBB,
                                          0x07, 0x08, 0xF6, 0x5C, 0x80, 0x00};
    RawVec3 gyro = decodeGyro(&sample[8]);
    RawSample raw = decodeSample(sample);
    CHECK(gyro.x == 0x0708);
    CHECK(gyro.y == -2468);
    CHECK(gyro.z == -32768);
    CHECK(gyro.x == raw.gyro.x);
    CHECK(gyro.y == raw.gyro.y);
    CHECK(gyro.z == raw.gyro.z);
  }

  TEST_CASE("la temperatura non cambia accel e gyro") {
    uint8_t a[SAMPLE_BYTES] = {1, 2, 3, 4, 5, 6, 0x00, 0x00, 7, 8, 9, 10, 11, 12};
    uint8_t b[SAMPLE_BYTES] = {1, 2, 3, 4, 5, 6, 0xFF, 0xFF, 7, 8, 9, 10, 11, 12};
    RawSample ra = decodeSample(a);
    RawSample rb = decodeSample(b);
    CHECK(ra.accel.x == rb.accel.x);
    CHECK(ra.accel.y == rb.accel.y);
    CHECK(ra.accel.z == rb.accel.z);
    CHECK(ra.gyro.x == rb.gyro.x);
    CHECK(ra.gyro.y == rb.gyro.y);
    CHECK(ra.gyro.z == rb.gyro.z);
  }
}

TEST_SUITE("accelToG") {
  TEST_CASE("2048 conteggi = 1 g") {
    RawSample raw = {};
    raw.accel = {2048, -2048, 0};
    Vec3 a = convertAccelToG(raw);
    CHECK(a.x == doctest::Approx(1.0));
    CHECK(a.y == doctest::Approx(-1.0));
    CHECK(a.z == doctest::Approx(0.0));
  }

  TEST_CASE("fondo scala = 16 g") {
    RawSample raw = {};
    raw.accel = {32767, -32768, 0};
    Vec3 a = convertAccelToG(raw);
    CHECK(a.x == doctest::Approx(15.9995));
    CHECK(a.y == doctest::Approx(-16.0));
  }
}

TEST_SUITE("gyroToDps") {
  TEST_CASE("164 conteggi = 10 °/s") {
    Vec3 g = convertGyroToDps(rawWithGyro(164, -328, 0), {0, 0, 0});
    CHECK(g.x == doctest::Approx(10.0));
    CHECK(g.y == doctest::Approx(-20.0));
    CHECK(g.z == doctest::Approx(0.0));
  }

  TEST_CASE("toglie l'offset") {
    Vec3 g = convertGyroToDps(rawWithGyro(164, 164, 164), {1.0f, -1.0f, 10.0f});
    CHECK(g.x == doctest::Approx(9.0));
    CHECK(g.y == doctest::Approx(11.0));
    CHECK(g.z == doctest::Approx(0.0));
  }
}

TEST_SUITE("GyroCalibration") {
  TEST_CASE("senza letture l'offset è 0") {
    GyroCalibration cal;
    Vec3 off = cal.computeOffsetDps(); // niente divisione per zero
    CHECK(cal.getCount() == 0);
    CHECK(off.x == doctest::Approx(0.0));
    CHECK(off.y == doctest::Approx(0.0));
    CHECK(off.z == doctest::Approx(0.0));
  }

  TEST_CASE("offset = media delle letture, in °/s") {
    GyroCalibration cal;
    cal.add(rawWithGyro(10, -10, 0));
    cal.add(rawWithGyro(20, -20, 0));
    cal.add(rawWithGyro(30, -30, 3));
    Vec3 off = cal.computeOffsetDps();
    CHECK(cal.getCount() == 3);
    CHECK(off.x == doctest::Approx(20.0 / 16.4));
    CHECK(off.y == doctest::Approx(-20.0 / 16.4));
    CHECK(off.z == doctest::Approx(1.0 / 16.4));
  }

  TEST_CASE("1000 letture a fondo scala non vanno in overflow") {
    GyroCalibration cal;
    for (int i = 0; i < 1000; i++)
      cal.add(rawWithGyro(32767, -32768, 0));
    Vec3 off = cal.computeOffsetDps();
    CHECK(off.x == doctest::Approx(32767.0 / 16.4));
    CHECK(off.y == doctest::Approx(-32768.0 / 16.4));
  }

  TEST_CASE("dopo la calibrazione il gyro fermo legge 0") {
    RawSample still = rawWithGyro(-25, 12, 7);
    GyroCalibration cal;
    for (int i = 0; i < 1000; i++)
      cal.add(still);
    Vec3 g = convertGyroToDps(still, cal.computeOffsetDps());
    CHECK(g.x == doctest::Approx(0.0));
    CHECK(g.y == doctest::Approx(0.0));
    CHECK(g.z == doctest::Approx(0.0));
  }

  TEST_CASE("deviazione: 0 senza letture e con letture tutte uguali") {
    GyroCalibration cal;
    CHECK(cal.computeDeviationDps() == 0.0f);
    for (int i = 0; i < 2000; i++)
      cal.add(rawWithGyro(-250, 120, 70)); // un offset grande non conta
    CHECK(cal.computeDeviationDps() == doctest::Approx(0.0));
  }

  TEST_CASE("deviazione: quella dell'asse che si muove di più, in °/s") {
    GyroCalibration cal;
    for (int i = 0; i < 2000; i++) {
      int16_t swing = i % 2 == 0 ? 16 : -16; // ±1 °/s circa sullo yaw
      cal.add(rawWithGyro(100 + 3 * (i % 2), -40, 100 + swing));
    }
    CHECK(cal.computeDeviationDps() == doctest::Approx(16.0 / 16.4));
    CHECK(cal.computeOffsetDps().z == doctest::Approx(100.0 / 16.4));
  }

  TEST_CASE("deviazione: 2000 letture a fondo scala non vanno in overflow") {
    GyroCalibration cal;
    for (int i = 0; i < 2000; i++)
      cal.add(rawWithGyro(i % 2 == 0 ? 32767 : -32768, 0, 0));
    CHECK(cal.computeDeviationDps() == doctest::Approx(32767.5 / 16.4));
  }
}

TEST_SUITE("toBody") {
  // Il montaggio della breadboard: avanti = -y, destra = -x, giù = -z del chip.
  const BoardAlignment ALIGNMENT = {
      {Axis::Y, -1}, {Axis::X, -1}, {Axis::Z, -1}};

  TEST_CASE("segue l'allineamento della scheda") {
    Vec3 body = convertToBody({1, 2, 3}, ALIGNMENT);
    CHECK(body.x == doctest::Approx(-2.0));
    CHECK(body.y == doctest::Approx(-1.0));
    CHECK(body.z == doctest::Approx(-3.0));
  }

  TEST_CASE("in piano e fermo: -1 g verso il basso") {
    Vec3 body = convertToBody({0, 0, 1}, ALIGNMENT);
    CHECK(body.x == doctest::Approx(0.0));
    CHECK(body.y == doctest::Approx(0.0));
    CHECK(body.z == doctest::Approx(-1.0));
  }

  TEST_CASE("l'allineamento identità non cambia niente") {
    const BoardAlignment identity = {
        {Axis::X, 1}, {Axis::Y, 1}, {Axis::Z, 1}};
    Vec3 body = convertToBody({1, 2, 3}, identity);
    CHECK(body.x == doctest::Approx(1.0));
    CHECK(body.y == doctest::Approx(2.0));
    CHECK(body.z == doctest::Approx(3.0));
  }
}

namespace {

// Il chip visto dal drone: che direzione (in FRD) prende un suo asse.
Vec3 chipAxisInBody(uint8_t code, const Vec3 &chipAxis) {
  return convertToBody(chipAxis, getBoardAlignment(code));
}

float determinant(uint8_t code) {
  Vec3 x = chipAxisInBody(code, {1, 0, 0});
  Vec3 y = chipAxisInBody(code, {0, 1, 0});
  Vec3 z = chipAxisInBody(code, {0, 0, 1});
  return x.x * (y.y * z.z - y.z * z.y) - x.y * (y.x * z.z - y.z * z.x) +
         x.z * (y.x * z.y - y.y * z.x);
}

} // namespace

TEST_SUITE("boardAlignmentFromCode") {
  TEST_CASE("3 è il montaggio della breadboard") {
    BoardAlignment a = getBoardAlignment(3);
    CHECK((a.forward.from == Axis::Y && a.forward.sign == -1));
    CHECK((a.right.from == Axis::X && a.right.sign == -1));
    CHECK((a.down.from == Axis::Z && a.down.sign == -1));
  }

  TEST_CASE("la freccia X finisce dove dice il codice") {
    const Vec3 arrow[4] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}};
    for (uint8_t code = 0; code < 8; code++) {
      CAPTURE(int(code));
      Vec3 x = chipAxisInBody(code, {1, 0, 0});
      CHECK(x.x == doctest::Approx(arrow[code & 3].x));
      CHECK(x.y == doctest::Approx(arrow[code & 3].y));
      CHECK(x.z == doctest::Approx(arrow[code & 3].z));
    }
  }

  TEST_CASE("z del chip in su, o in giù se capovolto") {
    for (uint8_t code = 0; code < 8; code++) {
      CAPTURE(int(code));
      CHECK(chipAxisInBody(code, {0, 0, 1}).z ==
            doctest::Approx(code < 4 ? -1.0 : 1.0));
    }
  }

  TEST_CASE("ogni codice è una rotazione (determinante +1)") {
    for (uint8_t code = 0; code < 8; code++) {
      CAPTURE(int(code));
      CHECK(determinant(code) == doctest::Approx(1.0));
    }
  }
}
