#pragma once
#include <Arduino.h>

#include "crsf_parser.h"

// La ricevente radio (ELRS / Crossfire) collegata in CRSF su una UART.
class Receiver {
public:
  static constexpr uint32_t BAUD = 420000;

  Receiver(HardwareSerial &serial, int rxPin, int txPin)
      : serial(serial), rxPin(rxPin), txPin(txPin) {}

  void begin();

  // Legge i byte arrivati. Restituisce quanti frame RC validi ha completato.
  int update();

  bool hasSignal() const; // frame ricevuti negli ultimi TIMEOUT_MS

  // Canali grezzi CRSF (172-1811, 0 = mai ricevuto), da 0.
  uint16_t getChannel(int i) const { return parser.getChannel(i); }
  const uint16_t *getChannels() const { return parser.getChannels(); }

private:
  static constexpr uint32_t TIMEOUT_MS = 500;

  HardwareSerial &serial;
  int rxPin;
  int txPin;
  CrsfParser parser;
  uint32_t lastFrameMs = 0; // 0 = nessun frame ancora
};
