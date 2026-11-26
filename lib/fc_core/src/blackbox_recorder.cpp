#include "blackbox_recorder.h"

using namespace fcp;

void BlackboxRecorder::begin(uint8_t *const *blocks, size_t blockCount,
                             uint16_t lastId) {
  this->blocks = blocks;

  size_t samples = blockCount * SAMPLES_PER_BLOCK;
  capacity = samples > UINT16_MAX ? UINT16_MAX : uint16_t(samples);

  // 0 vuol dire "nessuna registrazione": si salta.
  nextId = uint16_t(lastId + 1) == 0 ? 1 : uint16_t(lastId + 1);
}

void BlackboxRecorder::update(bool armed, bool switchOn,
                              const BlackboxSample &sample) {
  bool wanted = armed && switchOn;

  if (wanted && !wasWanted && capacity > 0) {
    recording = true;
    id = nextId;
    nextId = uint16_t(id + 1) == 0 ? 1 : uint16_t(id + 1);
    count = 0;
  }

  wasWanted = wanted;

  if (!wanted)
    recording = false;

  if (!recording)
    return;

  encodeBlackboxSample(sample, slot(count));
  count++;

  if (count == capacity)
    recording = false;
}

const uint8_t *BlackboxRecorder::getSample(uint16_t index) const {
  return index < count ? slot(index) : nullptr;
}

uint8_t *BlackboxRecorder::slot(uint16_t index) const {
  return blocks[index / SAMPLES_PER_BLOCK] +
         (index % SAMPLES_PER_BLOCK) * BLACKBOX_SAMPLE_LEN;
}
