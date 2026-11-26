#pragma once
#include <WiFi.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "interval.h"
#include "logger.h"

// Il collegamento WiFi con il PC: l'ESP32 entra nella rete di casa, si fa
// trovare come alphaflight.local e accetta un PC sulla porta TCP 5760.
//
//   WifiPort wifiPort(logger, WIFI_SSID, WIFI_PASSWORD);
//   wifiPort.update(now, armGuard.isArmed());
//
// Per Link è uno Stream come la Serial. I byte passano da due buffer suoi,
// che update() svuota e riempie ogni 5 ms senza aspettare: WiFiClient::write()
// con la rete inceppata fermerebbe il loop per secondi.
//
// Da armato la radio WiFi è spenta: trasmette a 2,4 GHz come la ricevente
// ELRS, e a pochi centimetri la assorderebbe. Accenderla e spegnerla dura
// decine di ms (spegnerla anche più di 65): lo fa un task sul core 0, così il
// loop sul core 1 non si ferma proprio mentre il drone si arma.
class WifiPort : public Stream {
public:
  static constexpr const char *HOSTNAME = "alphaflight";
  static constexpr uint16_t PORT = 5760;

  WifiPort(Logger &logger, const char *ssid, const char *password)
      : logger(logger), ssid(ssid), password(password) {}

  void begin();

  // Da chiamare a ogni giro di loop: stato del WiFi ogni 100 ms, scambio dei
  // byte ogni 5 ms. Non aspetta mai.
  void update(uint32_t nowUs, bool armed);

  // true se un PC è collegato sulla porta TCP.
  bool hasClient() const { return clientConnected; }

  int available() override;
  int read() override;
  int peek() override;
  size_t write(uint8_t byte) override;
  size_t write(const uint8_t *data, size_t length) override;

  // Spazio libero nel buffer di invio; 0 se non c'è nessun PC.
  int availableForWrite() override;

private:
  static constexpr size_t TX_BUFFER_SIZE = 2048;
  static constexpr size_t RX_BUFFER_SIZE = 256;

  // Il loop chiede il cambio (Off → TurningOn, On → TurningOff), il task lo
  // esegue e lo chiude (→ On, → Off). Nel mezzo il loop non tocca la radio.
  enum class Radio : uint8_t { Off, TurningOn, On, TurningOff };

  static void radioTask(void *self);
  void applyRadio();
  void requestRadio(Radio change);

  void turnOn();
  void turnOff();
  void checkWifi(bool armed);
  void startServices();
  void stopServices();
  void acceptClient();
  void dropClient();
  void receivePending();
  void sendPending();

  Logger &logger;
  const char *ssid;
  const char *password;

  WiFiServer server{PORT};
  WiFiClient client;

  TaskHandle_t radioTaskHandle = nullptr;
  std::atomic<Radio> radio{Radio::Off};

  bool online = false;          // collegati alla rete in questo momento
  bool servicesStarted = false; // mDNS e server
  bool clientConnected = false; // un PC collegato
  Interval checkTimer{100000};
  Interval transferTimer{5000};

  uint8_t txBuffer[TX_BUFFER_SIZE];
  size_t txLength = 0; // byte in attesa di partire

  uint8_t rxBuffer[RX_BUFFER_SIZE];
  size_t rxLength = 0;   // byte arrivati
  size_t rxPosition = 0; // il prossimo da leggere
};
