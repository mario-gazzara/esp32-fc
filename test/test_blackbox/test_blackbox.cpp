// Test Unity della registrazione in volo. Gira sia in locale
// (pio test -e native) sia sulla scheda (pio test -e esp32dev). Stessi casi
// di test_host/test_blackbox.cpp.
#include <unity.h>

#include <cstdint>

#include "blackbox_recorder.h"

using namespace fcp;

static constexpr size_t PER_BLOCK = BlackboxRecorder::SAMPLES_PER_BLOCK;

static uint8_t block0[BlackboxRecorder::BLOCK_BYTES];
static uint8_t block1[BlackboxRecorder::BLOCK_BYTES];
static uint8_t *const BLOCKS[] = {block0, block1};

// Un campione riconoscibile dal tempo.
static BlackboxSample at(uint32_t timeUs) {
  BlackboxSample sample{};
  sample.timeUs = timeUs;
  return sample;
}

// Il tempo di un campione registrato (i primi 4 byte, little-endian).
static uint32_t timeOf(const uint8_t *sample) {
  return uint32_t(sample[0]) | uint32_t(sample[1]) << 8 |
         uint32_t(sample[2]) << 16 | uint32_t(sample[3]) << 24;
}

// Due blocchi, numeri delle registrazioni da 1.
static BlackboxRecorder makeRecorder() {
  BlackboxRecorder recorder;
  recorder.begin(BLOCKS, 2, 0);
  return recorder;
}

void setUp() {}
void tearDown() {}

void test_capacity_is_the_blocks() {
  BlackboxRecorder recorder = makeRecorder();
  TEST_ASSERT_EQUAL(2 * PER_BLOCK, recorder.getCapacity());
  TEST_ASSERT_EQUAL_UINT16(0, recorder.getId());
  TEST_ASSERT_EQUAL_UINT16(0, recorder.getCount());
}

void test_no_recording_disarmed_or_switch_down() {
  BlackboxRecorder recorder = makeRecorder();
  recorder.update(false, true, at(1));
  recorder.update(true, false, at(2));
  TEST_ASSERT_FALSE(recorder.isRecording());
  TEST_ASSERT_EQUAL_UINT16(0, recorder.getCount());
}

void test_armed_with_switch_up_records_every_cycle() {
  BlackboxRecorder recorder = makeRecorder();
  for (uint32_t t = 1; t <= 3; t++)
    recorder.update(true, true, at(t));

  TEST_ASSERT_TRUE(recorder.isRecording());
  TEST_ASSERT_EQUAL_UINT16(1, recorder.getId());
  TEST_ASSERT_EQUAL_UINT16(3, recorder.getCount());
  TEST_ASSERT_EQUAL_UINT32(1, timeOf(recorder.getSample(0)));
  TEST_ASSERT_EQUAL_UINT32(3, timeOf(recorder.getSample(2)));
  TEST_ASSERT_NULL(recorder.getSample(3));
}

void test_switch_down_stops_and_keeps_the_recording() {
  BlackboxRecorder recorder = makeRecorder();
  recorder.update(true, true, at(1));
  recorder.update(true, true, at(2));
  recorder.update(true, false, at(3));

  TEST_ASSERT_FALSE(recorder.isRecording());
  TEST_ASSERT_EQUAL_UINT16(2, recorder.getCount());
  TEST_ASSERT_EQUAL_UINT32(2, timeOf(recorder.getSample(1)));
}

void test_disarm_stops() {
  BlackboxRecorder recorder = makeRecorder();
  recorder.update(true, true, at(1));
  recorder.update(false, true, at(2));

  TEST_ASSERT_FALSE(recorder.isRecording());
  TEST_ASSERT_EQUAL_UINT16(1, recorder.getCount());
}

void test_switch_already_up_starts_when_arming() {
  BlackboxRecorder recorder = makeRecorder();
  recorder.update(false, true, at(1));
  recorder.update(true, true, at(2));

  TEST_ASSERT_TRUE(recorder.isRecording());
  TEST_ASSERT_EQUAL_UINT32(2, timeOf(recorder.getSample(0)));
}

void test_samples_cross_blocks() {
  BlackboxRecorder recorder = makeRecorder();
  for (uint32_t t = 0; t < PER_BLOCK + 2; t++)
    recorder.update(true, true, at(t));

  TEST_ASSERT_EQUAL_UINT32(PER_BLOCK - 1,
                           timeOf(recorder.getSample(PER_BLOCK - 1)));
  TEST_ASSERT_EQUAL_UINT32(PER_BLOCK, timeOf(recorder.getSample(PER_BLOCK)));
  TEST_ASSERT_EQUAL_PTR(block1, recorder.getSample(PER_BLOCK));
}

void test_full_stops_and_restarts_only_after_switch_down_and_up() {
  BlackboxRecorder recorder = makeRecorder();
  for (uint32_t t = 0; t < 2 * PER_BLOCK + 10; t++)
    recorder.update(true, true, at(t));

  TEST_ASSERT_FALSE(recorder.isRecording());
  TEST_ASSERT_EQUAL(2 * PER_BLOCK, recorder.getCount());
  TEST_ASSERT_EQUAL_UINT16(1, recorder.getId());

  recorder.update(true, false, at(1000));
  recorder.update(true, true, at(1001));

  TEST_ASSERT_TRUE(recorder.isRecording());
  TEST_ASSERT_EQUAL_UINT16(2, recorder.getId());
  TEST_ASSERT_EQUAL_UINT16(1, recorder.getCount());
  TEST_ASSERT_EQUAL_UINT32(1001, timeOf(recorder.getSample(0)));
}

void test_ids_start_after_last_id_and_skip_zero() {
  BlackboxRecorder recorder;
  recorder.begin(BLOCKS, 2, 0xFFFF);
  recorder.update(true, true, at(1));
  TEST_ASSERT_EQUAL_UINT16(1, recorder.getId());

  recorder.begin(BLOCKS, 2, 41);
  recorder.update(true, false, at(2));
  recorder.update(true, true, at(3));
  TEST_ASSERT_EQUAL_UINT16(42, recorder.getId());
}

void test_no_memory_no_recording() {
  BlackboxRecorder recorder;
  recorder.begin(BLOCKS, 0, 0);
  recorder.update(true, true, at(1));

  TEST_ASSERT_FALSE(recorder.isRecording());
  TEST_ASSERT_EQUAL_UINT16(0, recorder.getId());
  TEST_ASSERT_NULL(recorder.getSample(0));
}

// ---------- runner ----------

static int runAllTests() {
  UNITY_BEGIN();
  RUN_TEST(test_capacity_is_the_blocks);
  RUN_TEST(test_no_recording_disarmed_or_switch_down);
  RUN_TEST(test_armed_with_switch_up_records_every_cycle);
  RUN_TEST(test_switch_down_stops_and_keeps_the_recording);
  RUN_TEST(test_disarm_stops);
  RUN_TEST(test_switch_already_up_starts_when_arming);
  RUN_TEST(test_samples_cross_blocks);
  RUN_TEST(test_full_stops_and_restarts_only_after_switch_down_and_up);
  RUN_TEST(test_ids_start_after_last_id_and_skip_zero);
  RUN_TEST(test_no_memory_no_recording);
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
