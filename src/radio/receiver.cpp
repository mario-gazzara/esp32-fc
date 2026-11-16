#include "receiver.h"

#include "utils/utils.h"

void Receiver::begin(HardwareSerial &serial, int rxPin, int txPin) {
  this->serial = &serial;
  serial.begin(BAUD, SERIAL_8N1, rxPin, txPin);
}

int Receiver::update() {
  int frames = 0;

  while (serial->available() > 0) {
    if (parser.feed(uint8_t(serial->read()))) {
      frames++;
      lastFrameMs = millis();
    }
  }
  return frames;
}

bool Receiver::hasSignal() const {
  return lastFrameMs != 0 && millis() - lastFrameMs < TIMEOUT_MS;
}

uint16_t Receiver::getThrottle() const {
  return convertRcToThrottle(parser.getChannel(THROTTLE_CHANNEL));
}

bool Receiver::isArmSwitchOn() const {
  return parser.getChannel(ARM_CHANNEL) > ARM_SWITCH_ON;
}
