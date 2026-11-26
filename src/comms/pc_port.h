#pragma once
#include <Arduino.h>

#include "wifi_port.h"

// La porta che Link usa verso il PC: il WiFi se c'è un PC collegato lì,
// altrimenti la USB. Così l'interfaccia funziona su tutte e due, e la USB
// resta disponibile quando il WiFi è spento.
//
//   PcPort pcPort(Serial, wifiPort);
//   Link pcLink(pcPort, FIRMWARE);
class PcPort : public Stream {
public:
  PcPort(Stream &usb, WifiPort &wifi) : usb(usb), wifi(wifi) {}

  int available() override { return getActive().available(); }
  int read() override { return getActive().read(); }
  int peek() override { return getActive().peek(); }
  size_t write(uint8_t byte) override { return getActive().write(byte); }

  size_t write(const uint8_t *data, size_t length) override {
    return getActive().write(data, length);
  }

  int availableForWrite() override { return getActive().availableForWrite(); }

private:
  // Vince il WiFi: con un PC collegato lì, la USB resta solo per il testo.
  Stream &getActive() {
    return wifi.hasClient() ? static_cast<Stream &>(wifi) : usb;
  }

  Stream &usb;
  WifiPort &wifi;
};
