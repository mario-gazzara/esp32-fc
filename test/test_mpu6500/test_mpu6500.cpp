// Test Unity della libreria mpu6500_math (la parte del driver MPU6500 che non
// dipende da Arduino). Gira sia in locale (pio test -e native) sia sulla
// scheda (pio test -e esp32dev).
#include <unity.h>

#include "mpu6500_math.h"

using namespace mpu6500;

// Tolleranza per i confronti tra float: i valori arrivano a ~2000 °/s e un
// float ha circa 7 cifre significative.
constexpr float TOL = 1e-3f;

void setUp() {}
void tearDown() {}

static RawSample rawWithGyro(int16_t x, int16_t y, int16_t z) {
  RawSample raw = {};
  raw.gyro = {x, y, z};
  return raw;
}

// ---------- decodeSample ----------

void test_decode_reads_big_endian_axes_in_order() {
  // Ogni valore ha byte diversi: assi scambiati o byte alto/basso invertiti
  // si vedono subito.
  const uint8_t data[SAMPLE_BYTES] = {
      0x01, 0x02, 0x03, 0x04, 0x05, 0x06, // accel x, y, z
      0xAA, 0xBB,                         // temperatura
      0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, // gyro x, y, z
  };
  RawSample raw = decodeSample(data);
  TEST_ASSERT_EQUAL_INT16(0x0102, raw.accel.x);
  TEST_ASSERT_EQUAL_INT16(0x0304, raw.accel.y);
  TEST_ASSERT_EQUAL_INT16(0x0506, raw.accel.z);
  TEST_ASSERT_EQUAL_INT16(0x0708, raw.gyro.x);
  TEST_ASSERT_EQUAL_INT16(0x090A, raw.gyro.y);
  TEST_ASSERT_EQUAL_INT16(0x0B0C, raw.gyro.z);
}

void test_decode_negative_values_twos_complement() {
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
  TEST_ASSERT_EQUAL_INT16(-1, raw.accel.x);
  TEST_ASSERT_EQUAL_INT16(-32768, raw.accel.y);
  TEST_ASSERT_EQUAL_INT16(32767, raw.accel.z);
  TEST_ASSERT_EQUAL_INT16(-2048, raw.gyro.x);
  TEST_ASSERT_EQUAL_INT16(-164, raw.gyro.y);
  TEST_ASSERT_EQUAL_INT16(0, raw.gyro.z);
}

void test_decode_gyro_matches_full_sample() {
  // Solo gyro: 6 byte da 0x43, come nella misura completa.
  const uint8_t sample[SAMPLE_BYTES] = {1, 2, 3, 4, 5, 6, 0xAA, 0xBB,
                                        0x07, 0x08, 0xF6, 0x5C, 0x80, 0x00};
  RawVec3 gyro = decodeGyro(&sample[8]);
  RawSample raw = decodeSample(sample);
  TEST_ASSERT_EQUAL_INT16(0x0708, gyro.x);
  TEST_ASSERT_EQUAL_INT16(-2468, gyro.y);
  TEST_ASSERT_EQUAL_INT16(-32768, gyro.z);
  TEST_ASSERT_EQUAL_INT16(raw.gyro.x, gyro.x);
  TEST_ASSERT_EQUAL_INT16(raw.gyro.y, gyro.y);
  TEST_ASSERT_EQUAL_INT16(raw.gyro.z, gyro.z);
}

void test_decode_ignores_temperature() {
  uint8_t a[SAMPLE_BYTES] = {1, 2, 3, 4, 5, 6, 0x00, 0x00, 7, 8, 9, 10, 11, 12};
  uint8_t b[SAMPLE_BYTES] = {1, 2, 3, 4, 5, 6, 0xFF, 0xFF, 7, 8, 9, 10, 11, 12};
  RawSample ra = decodeSample(a);
  RawSample rb = decodeSample(b);
  TEST_ASSERT_EQUAL_INT16(ra.accel.x, rb.accel.x);
  TEST_ASSERT_EQUAL_INT16(ra.accel.y, rb.accel.y);
  TEST_ASSERT_EQUAL_INT16(ra.accel.z, rb.accel.z);
  TEST_ASSERT_EQUAL_INT16(ra.gyro.x, rb.gyro.x);
  TEST_ASSERT_EQUAL_INT16(ra.gyro.y, rb.gyro.y);
  TEST_ASSERT_EQUAL_INT16(ra.gyro.z, rb.gyro.z);
}

// ---------- convertAccelToG ----------

void test_accel_2048_counts_is_1g() {
  RawSample raw = {};
  raw.accel = {2048, -2048, 0};
  Vec3 a = convertAccelToG(raw);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 1.0f, a.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -1.0f, a.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, a.z);
}

void test_accel_full_scale_is_16g() {
  RawSample raw = {};
  raw.accel = {32767, -32768, 0};
  Vec3 a = convertAccelToG(raw);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 15.9995f, a.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -16.0f, a.y);
}

// ---------- convertGyroToDps ----------

void test_gyro_164_counts_is_10dps() {
  Vec3 g = convertGyroToDps(rawWithGyro(164, -328, 0), {0, 0, 0});
  TEST_ASSERT_FLOAT_WITHIN(TOL, 10.0f, g.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -20.0f, g.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, g.z);
}

void test_gyro_subtracts_offset() {
  Vec3 g = convertGyroToDps(rawWithGyro(164, 164, 164), {1.0f, -1.0f, 10.0f});
  TEST_ASSERT_FLOAT_WITHIN(TOL, 9.0f, g.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 11.0f, g.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, g.z);
}

// ---------- GyroCalibration ----------

void test_calibration_without_samples_is_zero() {
  GyroCalibration cal;
  Vec3 off = cal.computeOffsetDps(); // niente divisione per zero
  TEST_ASSERT_EQUAL_INT(0, cal.getCount());
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, off.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, off.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, off.z);
}

void test_calibration_is_average_in_dps() {
  GyroCalibration cal;
  cal.add(rawWithGyro(10, -10, 0));
  cal.add(rawWithGyro(20, -20, 0));
  cal.add(rawWithGyro(30, -30, 3));
  Vec3 off = cal.computeOffsetDps();
  TEST_ASSERT_EQUAL_INT(3, cal.getCount());
  TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f / 16.4f, off.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -20.0f / 16.4f, off.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 1.0f / 16.4f, off.z);
}

void test_calibration_full_scale_does_not_overflow() {
  // 1000 letture a fondo scala: la somma (32.767.000) non ci starebbe in un
  // int16_t, in un int32_t sì.
  GyroCalibration cal;
  for (int i = 0; i < 1000; i++)
    cal.add(rawWithGyro(32767, -32768, 0));
  Vec3 off = cal.computeOffsetDps();
  TEST_ASSERT_FLOAT_WITHIN(TOL, 32767.0f / 16.4f, off.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -32768.0f / 16.4f, off.y);
}

void test_calibrated_gyro_reads_zero_at_rest() {
  // Sensore fermo con un errore fisso tipico: dopo la calibrazione il gyro
  // deve leggere 0 °/s.
  RawSample still = rawWithGyro(-25, 12, 7);
  GyroCalibration cal;
  for (int i = 0; i < 1000; i++)
    cal.add(still);
  Vec3 g = convertGyroToDps(still, cal.computeOffsetDps());
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, g.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, g.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, g.z);
}

void test_deviation_zero_without_motion() {
  GyroCalibration cal;
  TEST_ASSERT_EQUAL_FLOAT(0.0f, cal.computeDeviationDps());
  for (int i = 0; i < 2000; i++)
    cal.add(rawWithGyro(-250, 120, 70)); // un offset grande non conta
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, cal.computeDeviationDps());
}

void test_deviation_is_the_axis_that_moves_most() {
  GyroCalibration cal;
  for (int i = 0; i < 2000; i++) {
    int16_t swing = i % 2 == 0 ? 16 : -16; // ±1 °/s circa sullo yaw
    cal.add(rawWithGyro(100 + 3 * (i % 2), -40, 100 + swing));
  }
  TEST_ASSERT_FLOAT_WITHIN(TOL, 16.0f / 16.4f, cal.computeDeviationDps());
  TEST_ASSERT_FLOAT_WITHIN(TOL, 100.0f / 16.4f, cal.computeOffsetDps().z);
}

void test_deviation_full_scale_does_not_overflow() {
  GyroCalibration cal;
  for (int i = 0; i < 2000; i++)
    cal.add(rawWithGyro(i % 2 == 0 ? 32767 : -32768, 0, 0));
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 32767.5f / 16.4f, cal.computeDeviationDps());
}

// ---------- convertToBody ----------

// Il montaggio della breadboard: avanti = -y, destra = -x, giù = -z del chip.
static const BoardAlignment ALIGNMENT = {
    {Axis::Y, -1}, {Axis::X, -1}, {Axis::Z, -1}};

void test_body_follows_board_alignment() {
  // Valori tutti diversi: un asse scambiato o un segno sbagliato si vede.
  Vec3 body = convertToBody({1, 2, 3}, ALIGNMENT);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -2.0f, body.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -1.0f, body.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -3.0f, body.z);
}

void test_body_flat_at_rest_reads_minus_1g_down() {
  // Chip in piano: il cielo è +z del chip, quindi in FRD (z giù) -1 g.
  Vec3 body = convertToBody({0, 0, 1}, ALIGNMENT);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, body.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 0.0f, body.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, -1.0f, body.z);
}

void test_body_identity_alignment_changes_nothing() {
  const BoardAlignment identity = {
      {Axis::X, 1}, {Axis::Y, 1}, {Axis::Z, 1}};
  Vec3 body = convertToBody({1, 2, 3}, identity);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 1.0f, body.x);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 2.0f, body.y);
  TEST_ASSERT_FLOAT_WITHIN(TOL, 3.0f, body.z);
}

// ---------- getBoardAlignment ----------

// Il chip visto dal drone: che direzione (in FRD) prende un suo asse.
static Vec3 chipAxisInBody(uint8_t code, const Vec3 &chipAxis) {
  return convertToBody(chipAxis, getBoardAlignment(code));
}

static float determinant(uint8_t code) {
  Vec3 x = chipAxisInBody(code, {1, 0, 0});
  Vec3 y = chipAxisInBody(code, {0, 1, 0});
  Vec3 z = chipAxisInBody(code, {0, 0, 1});
  return x.x * (y.y * z.z - y.z * z.y) - x.y * (y.x * z.z - y.z * z.x) +
         x.z * (y.x * z.y - y.y * z.x);
}

void test_alignment_3_is_the_breadboard() {
  BoardAlignment a = getBoardAlignment(3);
  TEST_ASSERT_TRUE(a.forward.from == Axis::Y && a.forward.sign == -1);
  TEST_ASSERT_TRUE(a.right.from == Axis::X && a.right.sign == -1);
  TEST_ASSERT_TRUE(a.down.from == Axis::Z && a.down.sign == -1);
}

void test_alignment_x_arrow_points_where_it_says() {
  // Per codice: dove deve finire la freccia X del chip (avanti, destra,
  // dietro, sinistra), sia a faccia in su sia capovolto.
  const Vec3 arrow[4] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}};

  for (uint8_t code = 0; code < 8; code++) {
    Vec3 x = chipAxisInBody(code, {1, 0, 0});
    TEST_ASSERT_FLOAT_WITHIN(TOL, arrow[code & 3].x, x.x);
    TEST_ASSERT_FLOAT_WITHIN(TOL, arrow[code & 3].y, x.y);
    TEST_ASSERT_FLOAT_WITHIN(TOL, arrow[code & 3].z, x.z);
  }
}

void test_alignment_chip_z_up_or_down() {
  for (uint8_t code = 0; code < 8; code++) {
    // z del chip: verso l'alto (FRD z = -1) a faccia in su, giù capovolto.
    Vec3 z = chipAxisInBody(code, {0, 0, 1});
    TEST_ASSERT_FLOAT_WITHIN(TOL, code < 4 ? -1.0f : 1.0f, z.z);
  }
}

void test_alignment_every_code_is_a_rotation() {
  // Determinante +1: assi tutti diversi e terna destrorsa. Uno specchio (-1)
  // farebbe girare il drone al contrario su un asse.
  for (uint8_t code = 0; code < 8; code++)
    TEST_ASSERT_FLOAT_WITHIN(TOL, 1.0f, determinant(code));
}

// ---------- runner ----------

static int runAllTests() {
  UNITY_BEGIN();
  RUN_TEST(test_decode_reads_big_endian_axes_in_order);
  RUN_TEST(test_decode_negative_values_twos_complement);
  RUN_TEST(test_decode_gyro_matches_full_sample);
  RUN_TEST(test_decode_ignores_temperature);
  RUN_TEST(test_accel_2048_counts_is_1g);
  RUN_TEST(test_accel_full_scale_is_16g);
  RUN_TEST(test_gyro_164_counts_is_10dps);
  RUN_TEST(test_gyro_subtracts_offset);
  RUN_TEST(test_calibration_without_samples_is_zero);
  RUN_TEST(test_calibration_is_average_in_dps);
  RUN_TEST(test_calibration_full_scale_does_not_overflow);
  RUN_TEST(test_calibrated_gyro_reads_zero_at_rest);
  RUN_TEST(test_deviation_zero_without_motion);
  RUN_TEST(test_deviation_is_the_axis_that_moves_most);
  RUN_TEST(test_deviation_full_scale_does_not_overflow);
  RUN_TEST(test_body_follows_board_alignment);
  RUN_TEST(test_body_flat_at_rest_reads_minus_1g_down);
  RUN_TEST(test_body_identity_alignment_changes_nothing);
  RUN_TEST(test_alignment_3_is_the_breadboard);
  RUN_TEST(test_alignment_x_arrow_points_where_it_says);
  RUN_TEST(test_alignment_chip_z_up_or_down);
  RUN_TEST(test_alignment_every_code_is_a_rotation);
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
