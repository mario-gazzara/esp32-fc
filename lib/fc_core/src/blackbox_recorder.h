#pragma once
#include <cstddef>
#include <cstdint>

#include "fc_protocol.h"

// La registrazione in volo, in RAM: un campione per giro di controllo, già
// codificato come nei frame BLACKBOX_DATA. La memoria arriva da fuori in
// blocchi, perché sull'ESP32 un blocco unico grande quanto serve non c'è.
//
// Parte quando "armato e interruttore su" diventa vero, si ferma quando
// diventa falso o la memoria è piena. Una registrazione nuova sostituisce la
// vecchia; quella finita resta finché non ne parte un'altra.
class BlackboxRecorder {
public:
  static constexpr size_t SAMPLES_PER_BLOCK = 195;
  static constexpr size_t BLOCK_BYTES =
      SAMPLES_PER_BLOCK * fcp::BLACKBOX_SAMPLE_LEN; // 8190

  // blockCount blocchi da BLOCK_BYTES. lastId: da dove partono i numeri
  // delle registrazioni.
  void begin(uint8_t *const *blocks, size_t blockCount, uint16_t lastId);

  // A ogni giro di controllo.
  void update(bool armed, bool switchOn, const fcp::BlackboxSample &sample);

  bool isRecording() const { return recording; }
  uint16_t getId() const { return id; } // 0 = ancora nessuna registrazione
  uint16_t getCount() const { return count; }
  uint16_t getCapacity() const { return capacity; }

  // Il campione "index" codificato, nullptr se non è stato registrato.
  const uint8_t *getSample(uint16_t index) const;

private:
  uint8_t *slot(uint16_t index) const;

  uint8_t *const *blocks = nullptr;
  uint16_t capacity = 0;

  bool recording = false;
  bool wasWanted = false; // armato e interruttore su, al giro prima
  uint16_t id = 0;
  uint16_t nextId = 1;
  uint16_t count = 0;
};
