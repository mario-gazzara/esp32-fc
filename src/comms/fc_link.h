#pragma once
#include <Arduino.h>

#include "fc_protocol.h"
#include "fc_session.h"
#include "interval.h"

// Il collegamento con l'interfaccia web, su uno Stream: la seriale USB o il
// WiFi (vedi PcPort).
//
// Usa la libreria del protocollo (fc_protocol) su un canale concreto: legge i
// byte dallo Stream, li passa al parser, risponde ai comandi e manda la
// telemetria. Le regole della conversazione (HELLO, timeout, frequenze) sono
// in fcp::Session; qui c'è solo la parte che tocca lo Stream.
//
//   Link pcLink(Serial, "esp32-fc");
//
//   void loop() {
//     uint32_t now = micros();
//     pcLink.update(now);
//     if (pcLink.shouldSendImu(now))
//       pcLink.sendImu(msg);
//   }
//
// La telemetria non blocca mai il loop: se nel buffer di trasmissione dello
// Stream non c'è posto per un frame intero, il frame viene scartato.
class Link {
public:
  // firmware: nome del firmware, mandato nella risposta INFO.
  Link(Stream &stream, const char *firmware)
      : stream(stream), firmware(firmware) {}

  // Da chiamare a ogni giro di loop: legge i comandi arrivati e controlla il
  // timeout di HELLO.
  void update(uint32_t nowUs);

  // true: c'è l'interfaccia, si parla in binario.
  // false: nessuno collegato, si stampa testo per il monitor di PlatformIO.
  bool isConnected() const { return session.isConnected(); }

  // true quando è ora di mandare il prossimo IMU / RC, alla frequenza chiesta
  // dall'interfaccia. Sempre false se non collegati o se la frequenza è 0.
  bool shouldSendImu(uint32_t nowUs);
  bool shouldSendRc(uint32_t nowUs);

  void sendImu(const fcp::ImuMsg &msg);
  void sendRc(const fcp::RcMsg &msg);
  void sendStatus(const fcp::StatusMsg &msg);
  void sendBattery(const fcp::BatteryMsg &msg);

  // Le impostazioni attuali del drone. Link le manda (CONFIG) dopo ogni INFO,
  // e subito se cambiano mentre l'interfaccia è collegata.
  void setConfig(const fcp::ConfigMsg &msg);

  // true se l'interfaccia ha chiesto un nuovo allineamento dell'IMU (vedi
  // fcp::Session::takeAlignment). Chi lo applica poi chiama setConfig().
  bool takeAlignmentRequest(uint8_t &alignment) {
    return session.takeAlignment(alignment);
  }

  // Come takeAlignmentRequest, per la zona morta degli stick.
  bool takeDeadbandRequest(fcp::DeadbandMsg &deadband) {
    return session.takeDeadband(deadband);
  }

  // Come takeAlignmentRequest, per la mappa dei canali.
  bool takeChannelMapRequest(fcp::ChannelMapMsg &channelMap) {
    return session.takeChannelMap(channelMap);
  }

  // Come takeAlignmentRequest, per il verso di un motore.
  bool takeMotorDirectionRequest(fcp::MotorDirectionMsg &direction) {
    return session.takeMotorDirection(direction);
  }

  // Come takeAlignmentRequest, per PID e rate degli assi.
  bool takeTuningRequest(fcp::TuningMsg &tuning) {
    return session.takeTuning(tuning);
  }

  // Come takeAlignmentRequest, per i campioni della registrazione.
  bool takeBlackboxReadRequest(fcp::BlackboxReadMsg &read) {
    return session.takeBlackboxRead(read);
  }

  // true una volta sola per ogni richiesta di calibrare il gyro.
  bool takeGyroCalibrationRequest() { return session.takeGyroCalibration(); }

  // Solo se collegati.
  void sendBlackboxStatus(const fcp::BlackboxStatusMsg &msg);

  // Fino a BLACKBOX_SAMPLES_PER_FRAME campioni già codificati. false se non
  // collegati o senza posto nel buffer: da rimandare.
  bool sendBlackboxData(uint16_t id, uint16_t first,
                        const uint8_t *const *samples, uint8_t count);

  // Manda un messaggio come frame LOG, che finisce nella console
  // dell'interfaccia. Se non è collegata non fa niente: a scegliere dove va
  // un messaggio ci pensa Logger.
  void sendLog(fcp::LogLevel level, const char *text);

private:
  // Manda i primi "length" byte di txFrame, solo se ci stanno tutti nel
  // buffer di trasmissione. false se il frame è stato scartato.
  bool send(size_t length);

  // Rifà i timer quando l'interfaccia cambia le frequenze.
  void syncTimers();

  Stream &stream;
  const char *firmware;
  fcp::ConfigMsg config{0};

  fcp::FrameParser parser;
  fcp::Session session;

  // Frequenze con cui sono stati creati i timer qui sotto.
  uint16_t imuHz = 0;
  uint16_t rcHz = 0;
  Interval imuTimer{1};
  Interval rcTimer{1};

  uint8_t txFrame[fcp::MAX_FRAME];
};
