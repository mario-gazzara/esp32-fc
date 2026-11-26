#include "receiver.h"

void Receiver::begin() { serial.begin(BAUD, SERIAL_8N1, rxPin, txPin); }

int Receiver::update() {
  int frames = 0;
  uint8_t buffer[64];
  size_t count;

  // A blocchi: ogni read() della seriale prende un lock, uno per byte costava
  // decine di µs a frame.
  while ((count = serial.read(buffer, sizeof(buffer))) > 0) {
    for (size_t i = 0; i < count; i++) {
      if (parser.feed(buffer[i])) {
        frames++;
        lastFrameMs = millis();
      }
    }
  }
  return frames;
}

bool Receiver::hasSignal() const {
  return lastFrameMs != 0 && millis() - lastFrameMs < TIMEOUT_MS;
}
