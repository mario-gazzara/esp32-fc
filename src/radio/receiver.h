#pragma once
#include <Arduino.h>

#include "crsf_parser.h"

// La ricevente radio (ELRS / Crossfire) collegata in CRSF su una UART.
class Receiver {
public:
  static constexpr uint32_t BAUD = 420000;

  void begin(HardwareSerial &serial, int rxPin, int txPin);

  // Legge i byte arrivati. Restituisce quanti frame RC validi ha completato.
  int update();

  bool hasSignal() const; // frame ricevuti negli ultimi TIMEOUT_MS
  uint16_t getThrottle() const; // 0..Motor::THROTTLE_MAX, con zona morta
  bool isArmSwitchOn() const;

  // Canali grezzi CRSF (172-1811, 0 = mai ricevuto), da 0.
  uint16_t getChannel(int i) const { return parser.getChannel(i); }
  const uint16_t *getChannels() const { return parser.getChannels(); }

private:
  static constexpr int THROTTLE_CHANNEL = 2;      // CH3
  static constexpr int ARM_CHANNEL = 4;           // CH5 (AUX1)
  static constexpr uint16_t ARM_SWITCH_ON = 1500; // sopra = su
  static constexpr uint32_t TIMEOUT_MS = 500;

  HardwareSerial *serial = nullptr;
  CrsfParser parser;
  uint32_t lastFrameMs = 0; // 0 = nessun frame ancora
};
