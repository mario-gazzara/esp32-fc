#include <Arduino.h>

#include "crsf_parser.h"

// UART2 collegata alla ricevente (ELRS / Crossfire).
// CRSF viaggia a 420000 baud, 8N1. Pin di default di Serial2 sull'ESP32.
constexpr int CRSF_RX_PIN = 16; // RX dell'ESP32 <- TX della ricevente
constexpr int CRSF_TX_PIN =
    17; // TX dell'ESP32 -> RX della ricevente (telemetria)
constexpr uint32_t CRSF_BAUD = 420000;

constexpr uint32_t REPORT_INTERVAL_US = 1000000; // stampa stato ogni secondo
constexpr uint32_t LINK_TIMEOUT_US =
    500000; // nessun frame da 500 ms = link perso

CrsfParser crsf;

uint32_t packetsInWindow = 0;
uint32_t lastPacketUs = 0;
uint32_t lastReportUs = 0;

void setup() {
  Serial.begin(115200);
  Serial2.begin(CRSF_BAUD, SERIAL_8N1, CRSF_RX_PIN, CRSF_TX_PIN);
  Serial.println(
      "esp32-fc: in ascolto CRSF su UART2 (RX=16, TX=17, 420000 baud)");
}

void readCrsf() {
  // Svuota tutto quello che c'è nel buffer: feed() torna true solo sul
  // byte che chiude un frame RC valido.
  while (Serial2.available() > 0) {
    if (crsf.feed(static_cast<uint8_t>(Serial2.read()))) {
      packetsInWindow++;
      lastPacketUs = micros();
    }
  }
}

void reportStatus(uint32_t now) {
  bool linkUp = lastPacketUs != 0 && (now - lastPacketUs) < LINK_TIMEOUT_US;

  Serial.printf("link=%s  frame/s=%lu  ch:", linkUp ? "OK " : "LOST",
                static_cast<unsigned long>(packetsInWindow));

  for (int i = 0; i < CrsfParser::MAX_CHANNELS; i++)
    Serial.printf(" %4u", crsf.channel(i));

  Serial.println();

  packetsInWindow = 0;
}

void loop() {
  readCrsf();

  uint32_t now = micros();

  if (now - lastReportUs >= REPORT_INTERVAL_US) {
    lastReportUs = now;
    reportStatus(now);
  }
}
