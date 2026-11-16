#include "receiver.h"

void Receiver::begin() { serial.begin(BAUD, SERIAL_8N1, rxPin, txPin); }

int Receiver::update() {
  int frames = 0;

  while (serial.available() > 0) {
    if (parser.feed(uint8_t(serial.read()))) {
      frames++;
      lastFrameMs = millis();
    }
  }
  return frames;
}

bool Receiver::hasSignal() const {
  return lastFrameMs != 0 && millis() - lastFrameMs < TIMEOUT_MS;
}
