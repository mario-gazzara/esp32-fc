// Test doctest della registrazione in volo, da eseguire e debuggare in
// locale: `make -C test_host test`. Stessi casi dei test Unity in
// test/test_blackbox.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdint>

#include "blackbox_recorder.h"

using namespace fcp;

namespace {

constexpr size_t PER_BLOCK = BlackboxRecorder::SAMPLES_PER_BLOCK;

uint8_t block0[BlackboxRecorder::BLOCK_BYTES];
uint8_t block1[BlackboxRecorder::BLOCK_BYTES];
uint8_t *const BLOCKS[] = {block0, block1};

// Un campione riconoscibile dal tempo.
BlackboxSample at(uint32_t timeUs) {
  BlackboxSample sample{};
  sample.timeUs = timeUs;
  return sample;
}

// Il tempo di un campione registrato (i primi 4 byte, little-endian).
uint32_t timeOf(const uint8_t *sample) {
  return uint32_t(sample[0]) | uint32_t(sample[1]) << 8 |
         uint32_t(sample[2]) << 16 | uint32_t(sample[3]) << 24;
}

// Due blocchi, numeri delle registrazioni da 1.
BlackboxRecorder makeRecorder() {
  BlackboxRecorder recorder;
  recorder.begin(BLOCKS, 2, 0);
  return recorder;
}

} // namespace

TEST_SUITE("BlackboxRecorder") {
  TEST_CASE("la capacità è quella dei blocchi") {
    BlackboxRecorder recorder = makeRecorder();
    CHECK(recorder.getCapacity() == 2 * PER_BLOCK);
    CHECK(recorder.getId() == 0);
    CHECK(recorder.getCount() == 0);
  }

  TEST_CASE("non registra da disarmato o con l'interruttore giù") {
    BlackboxRecorder recorder = makeRecorder();
    recorder.update(false, true, at(1));
    recorder.update(true, false, at(2));
    CHECK_FALSE(recorder.isRecording());
    CHECK(recorder.getCount() == 0);
  }

  TEST_CASE("armato con l'interruttore su registra un campione per giro") {
    BlackboxRecorder recorder = makeRecorder();
    for (uint32_t t = 1; t <= 3; t++)
      recorder.update(true, true, at(t));

    CHECK(recorder.isRecording());
    CHECK(recorder.getId() == 1);
    CHECK(recorder.getCount() == 3);
    CHECK(timeOf(recorder.getSample(0)) == 1);
    CHECK(timeOf(recorder.getSample(2)) == 3);
    CHECK(recorder.getSample(3) == nullptr);
  }

  TEST_CASE("interruttore giù: si ferma e la registrazione resta") {
    BlackboxRecorder recorder = makeRecorder();
    recorder.update(true, true, at(1));
    recorder.update(true, true, at(2));
    recorder.update(true, false, at(3));

    CHECK_FALSE(recorder.isRecording());
    CHECK(recorder.getCount() == 2);
    CHECK(timeOf(recorder.getSample(1)) == 2);
  }

  TEST_CASE("disarmo: si ferma") {
    BlackboxRecorder recorder = makeRecorder();
    recorder.update(true, true, at(1));
    recorder.update(false, true, at(2));

    CHECK_FALSE(recorder.isRecording());
    CHECK(recorder.getCount() == 1);
  }

  TEST_CASE("interruttore già su all'armamento: parte con l'armamento") {
    BlackboxRecorder recorder = makeRecorder();
    recorder.update(false, true, at(1));
    recorder.update(true, true, at(2));

    CHECK(recorder.isRecording());
    CHECK(timeOf(recorder.getSample(0)) == 2);
  }

  TEST_CASE("i campioni passano da un blocco all'altro") {
    BlackboxRecorder recorder = makeRecorder();
    for (uint32_t t = 0; t < PER_BLOCK + 2; t++)
      recorder.update(true, true, at(t));

    CHECK(timeOf(recorder.getSample(PER_BLOCK - 1)) == PER_BLOCK - 1);
    CHECK(timeOf(recorder.getSample(PER_BLOCK)) == PER_BLOCK);
    CHECK(recorder.getSample(PER_BLOCK) == block1);
  }

  TEST_CASE("memoria piena: si ferma e riparte solo da interruttore giù e su") {
    BlackboxRecorder recorder = makeRecorder();
    for (uint32_t t = 0; t < 2 * PER_BLOCK + 10; t++)
      recorder.update(true, true, at(t));

    CHECK_FALSE(recorder.isRecording());
    CHECK(recorder.getCount() == 2 * PER_BLOCK);
    CHECK(recorder.getId() == 1);

    recorder.update(true, false, at(1000));
    recorder.update(true, true, at(1001));

    CHECK(recorder.isRecording());
    CHECK(recorder.getId() == 2);
    CHECK(recorder.getCount() == 1);
    CHECK(timeOf(recorder.getSample(0)) == 1001);
  }

  TEST_CASE("i numeri partono da lastId + 1 e saltano lo 0") {
    BlackboxRecorder recorder;
    recorder.begin(BLOCKS, 2, 0xFFFF);
    recorder.update(true, true, at(1));
    CHECK(recorder.getId() == 1);

    recorder.begin(BLOCKS, 2, 41);
    recorder.update(true, false, at(2));
    recorder.update(true, true, at(3));
    CHECK(recorder.getId() == 42);
  }

  TEST_CASE("senza memoria non registra") {
    BlackboxRecorder recorder;
    recorder.begin(BLOCKS, 0, 0);
    recorder.update(true, true, at(1));

    CHECK_FALSE(recorder.isRecording());
    CHECK(recorder.getId() == 0);
    CHECK(recorder.getSample(0) == nullptr);
  }
}
