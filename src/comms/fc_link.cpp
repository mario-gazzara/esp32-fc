#include "fc_link.h"

using namespace fcp;

namespace {

// Periodo in µs per una frequenza in Hz (diversa da 0).
uint32_t computePeriodUs(uint16_t hz) { return 1000000UL / hz; }

} // namespace

void Link::update(uint32_t nowUs) {
  // Dal PC arrivano pochi byte (un HELLO al secondo): li leggiamo tutti.
  while (stream.available() > 0) {
    if (!parser.feed(uint8_t(stream.read())))
      continue;

    Session::Reply reply = session.handleFrame(
        parser.getType(), parser.getPayload(), parser.getLength(), nowUs);

    if (reply == Session::Reply::Info) {
      send(encodeInfo(VERSION, firmware, txFrame));
      send(encodeConfig(config, txFrame));
    }
  }

  session.update(nowUs);
  syncTimers();
}

void Link::syncTimers() {
  if (session.getImuHz() != imuHz) {
    imuHz = session.getImuHz();
    if (imuHz > 0)
      imuTimer = Interval(computePeriodUs(imuHz));
  }

  if (session.getRcHz() != rcHz) {
    rcHz = session.getRcHz();
    if (rcHz > 0)
      rcTimer = Interval(computePeriodUs(rcHz));
  }
}

bool Link::shouldSendImu(uint32_t nowUs) {
  return isConnected() && imuHz > 0 && imuTimer.isReady(nowUs);
}

bool Link::shouldSendRc(uint32_t nowUs) {
  return isConnected() && rcHz > 0 && rcTimer.isReady(nowUs);
}

void Link::sendImu(const ImuMsg &msg) { send(encodeImu(msg, txFrame)); }

void Link::sendRc(const RcMsg &msg) { send(encodeRc(msg, txFrame)); }

void Link::sendStatus(const StatusMsg &msg) {
  send(encodeStatus(msg, txFrame));
}

void Link::sendBattery(const BatteryMsg &msg) {
  send(encodeBattery(msg, txFrame));
}

void Link::sendBlackboxStatus(const BlackboxStatusMsg &msg) {
  if (isConnected())
    send(encodeBlackboxStatus(msg, txFrame));
}

bool Link::sendBlackboxData(uint16_t id, uint16_t first,
                            const uint8_t *const *samples, uint8_t count) {
  return isConnected() &&
         send(encodeBlackboxData(id, first, samples, count, txFrame));
}

void Link::setConfig(const ConfigMsg &msg) {
  config = msg;

  if (isConnected())
    send(encodeConfig(config, txFrame));
}

void Link::sendLog(LogLevel level, const char *text) {
  // Se il testo è più lungo del payload massimo (254 byte) lo taglia
  // encodeLog, che sa non spezzare i caratteri UTF-8.
  if (isConnected())
    send(encodeLog(level, text, txFrame));
}

bool Link::send(size_t length) {
  // write() aspetterebbe che si liberi spazio: meglio perdere un frame di
  // telemetria che ritardare il loop.
  if (stream.availableForWrite() < int(length))
    return false;

  stream.write(txFrame, length);
  return true;
}
