#include "wifi_port.h"

#include <ESPmDNS.h>
#include <cerrno>
#include <cstring>
#include <lwip/sockets.h>

using namespace std;

namespace {

// Il loop gira sul core 1: il task della radio sta sull'altro.
constexpr BaseType_t RADIO_CORE = 0;
constexpr uint32_t RADIO_STACK_BYTES = 8192;
constexpr UBaseType_t RADIO_PRIORITY = 1;

} // namespace

void WifiPort::begin() {
  // Il nome va dato prima di accendere il WiFi. Nome e password della rete
  // sono già nel firmware: senza persistent l'ESP32 non li ricopia in flash,
  // e scrivere la flash ferma tutti e due i core.
  WiFi.setHostname(HOSTNAME);
  WiFi.persistent(false);

  xTaskCreatePinnedToCore(radioTask, "wifi_radio", RADIO_STACK_BYTES, this,
                          RADIO_PRIORITY, &radioTaskHandle, RADIO_CORE);
  turnOn();
}

void WifiPort::update(uint32_t nowUs, bool armed) {
  if (checkTimer.isReady(nowUs))
    checkWifi(armed);

  if (transferTimer.isReady(nowUs)) {
    receivePending();
    sendPending();
  }
}

int WifiPort::available() { return int(rxLength - rxPosition); }

int WifiPort::read() {
  return rxPosition < rxLength ? rxBuffer[rxPosition++] : -1;
}

int WifiPort::peek() {
  return rxPosition < rxLength ? rxBuffer[rxPosition] : -1;
}

size_t WifiPort::write(uint8_t byte) { return write(&byte, 1); }

size_t WifiPort::write(const uint8_t *data, size_t length) {
  if (!clientConnected)
    return 0;

  // Quello che non ci sta si perde: Link guarda prima availableForWrite().
  size_t count = min(length, TX_BUFFER_SIZE - txLength);
  memcpy(txBuffer + txLength, data, count);
  txLength += count;

  return count;
}

int WifiPort::availableForWrite() {
  return clientConnected ? int(TX_BUFFER_SIZE - txLength) : 0;
}

void WifiPort::radioTask(void *self) {
  WifiPort &port = *static_cast<WifiPort *>(self);

  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY); // aspetta requestRadio()
    port.applyRadio();
  }
}

void WifiPort::applyRadio() {
  if (radio == Radio::TurningOn) {
    WiFi.mode(WIFI_STA);
    // Senza risparmio energetico: la radio dormiva tra un pacchetto e l'altro
    // e il ping arrivava a 90-200 ms.
    WiFi.setSleep(false);
    WiFi.begin(ssid, password); // torna subito, si collega in sottofondo
    radio = Radio::On;
  } else if (radio == Radio::TurningOff) {
    MDNS.end();
    WiFi.mode(WIFI_OFF);
    radio = Radio::Off;
  }
}

void WifiPort::requestRadio(Radio change) {
  radio = change;
  xTaskNotifyGive(radioTaskHandle);
}

void WifiPort::turnOn() {
  logger.logInfo("WiFi: mi collego a %s", ssid);
  requestRadio(Radio::TurningOn);
}

void WifiPort::turnOff() {
  online = false;
  stopServices();
  logger.logInfo("WiFi spento finché il drone è armato");
  requestRadio(Radio::TurningOff);
}

void WifiPort::checkWifi(bool armed) {
  Radio state = radio;

  // Il task sta accendendo o spegnendo: la radio è sua.
  if (state == Radio::TurningOn || state == Radio::TurningOff)
    return;

  if (armed && state == Radio::On) {
    // Con un PC collegato prima lo si saluta, e la radio si spegne al
    // controllo dopo: così il messaggio e la chiusura fanno in tempo a partire.
    if (!clientConnected) {
      turnOff();
      return;
    }

    logger.logWarning("WiFi: il drone è armato, chiudo il collegamento");
    sendPending();

    if (clientConnected)
      dropClient();

    return;
  }

  if (!armed && state == Radio::Off) {
    turnOn();
    return;
  }

  if (state == Radio::Off)
    return;

  bool connected = WiFi.status() == WL_CONNECTED;

  if (connected != online) {
    online = connected;

    if (online) {
      logger.logInfo("WiFi connesso: %s", WiFi.localIP().toString().c_str());
    } else {
      logger.logWarning("WiFi perso, riprovo");

      if (clientConnected)
        dropClient();
    }
  }

  if (!online)
    return;

  if (!servicesStarted)
    startServices();

  acceptClient();
}

void WifiPort::startServices() {
  servicesStarted = true;

  if (!MDNS.begin(HOSTNAME))
    logger.logError("mDNS non partito: usa l'IP al posto del nome");

  // Ogni invio parte subito (niente Nagle): i byte li raggruppa già
  // sendPending().
  server.setNoDelay(true);
  server.begin();
  logger.logInfo("WiFi: in ascolto su %s.local:%u", HOSTNAME, PORT);
}

// mDNS lo chiude il task insieme alla radio: anche quello aspetta.
void WifiPort::stopServices() {
  if (clientConnected)
    dropClient();

  if (!servicesStarted)
    return;

  servicesStarted = false;
  server.end();
}

void WifiPort::acceptClient() {
  WiFiClient incoming = server.accept();

  if (!incoming)
    return;

  // Vince l'ultimo arrivato: se c'era già un PC, la sua connessione è morta.
  client.stop();
  client = incoming;
  clientConnected = true;
  txLength = 0;
  rxLength = rxPosition = 0;

  logger.logInfo("WiFi: PC collegato da %s",
                 client.remoteIP().toString().c_str());
}

void WifiPort::dropClient() {
  clientConnected = false;
  // Prima la FIN dietro ai byte già in coda: chiudendo con qualcosa ancora da
  // leggere, lwIP manderebbe un RST e il PC perderebbe gli ultimi messaggi.
  shutdown(client.fd(), SHUT_WR);
  client.stop();
  txLength = 0;
  rxLength = rxPosition = 0;

  logger.logInfo("WiFi: PC scollegato");
}

void WifiPort::receivePending() {
  // Link legge tutto a ogni giro: di solito qui il buffer è già vuoto.
  if (!clientConnected || rxPosition < rxLength)
    return;

  int received = recv(client.fd(), rxBuffer, RX_BUFFER_SIZE, MSG_DONTWAIT);

  // 0: il PC ha chiuso. EWOULDBLOCK: non è arrivato niente.
  if (received == 0 || (received < 0 && errno != EWOULDBLOCK)) {
    dropClient();
    return;
  }

  if (received < 0)
    return;

  rxLength = received;
  rxPosition = 0;
}

void WifiPort::sendPending() {
  if (!clientConnected || txLength == 0)
    return;

  // MSG_DONTWAIT: lwIP prende quello che sta nel suo buffer e torna subito.
  int sent = send(client.fd(), txBuffer, txLength, MSG_DONTWAIT);

  if (sent < 0) {
    // EWOULDBLOCK: il buffer di lwIP è pieno, si riprova al prossimo giro.
    if (errno != EWOULDBLOCK)
      dropClient();

    return;
  }

  txLength -= sent;
  memmove(txBuffer, txBuffer + sent, txLength);
}
