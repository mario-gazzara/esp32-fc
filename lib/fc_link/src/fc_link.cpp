#include "fc_link.h"

#include <cstdarg>

namespace {

// Periodo in µs per una frequenza in Hz (diversa da 0).
uint32_t periodUs(uint16_t hz) { return 1000000UL / hz; }

} // namespace

void Link::begin(Stream &stream, const char *firmware) {
  this->stream = &stream;
  this->firmware = firmware;
}

void Link::update(uint32_t nowUs) {
  if (stream == nullptr)
    return;

  // Dal PC arrivano pochi byte (un HELLO al secondo): li leggiamo tutti.
  while (stream->available() > 0) {
    if (!parser.feed(uint8_t(stream->read())))
      continue;

    fcp::Session::Reply reply = session.handleFrame(
        parser.type(), parser.payload(), parser.length(), nowUs);

    if (reply == fcp::Session::Reply::Info) {
      send(fcp::encodeInfo(fcp::VERSION, firmware, txFrame));
      send(fcp::encodeConfig(config, txFrame));
    }
  }

  session.update(nowUs);
  syncTimers();
}

void Link::syncTimers() {
  if (session.imuHz() != imuHz) {
    imuHz = session.imuHz();
    if (imuHz > 0)
      imuTimer = Interval(periodUs(imuHz));
  }

  if (session.rcHz() != rcHz) {
    rcHz = session.rcHz();
    if (rcHz > 0)
      rcTimer = Interval(periodUs(rcHz));
  }
}

bool Link::shouldSendImu(uint32_t nowUs) {
  return connected() && imuHz > 0 && imuTimer.ready(nowUs);
}

bool Link::shouldSendRc(uint32_t nowUs) {
  return connected() && rcHz > 0 && rcTimer.ready(nowUs);
}

void Link::sendImu(const fcp::ImuMsg &msg) { send(fcp::encodeImu(msg, txFrame)); }

void Link::sendRc(const fcp::RcMsg &msg) { send(fcp::encodeRc(msg, txFrame)); }

void Link::sendStatus(const fcp::StatusMsg &msg) {
  send(fcp::encodeStatus(msg, txFrame));
}

void Link::sendBattery(const fcp::BatteryMsg &msg) {
  send(fcp::encodeBattery(msg, txFrame));
}

void Link::setConfig(const fcp::ConfigMsg &msg) {
  config = msg;

  if (connected())
    send(fcp::encodeConfig(config, txFrame));
}

void Link::log(fcp::LogLevel level, const char *format, ...) {
  if (stream == nullptr)
    return;

  // Più grande del payload massimo (254 byte di testo): se il testo è troppo
  // lungo lo taglia encodeLog, che sa non spezzare i caratteri UTF-8.
  char text[320];

  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);

  if (connected())
    send(fcp::encodeLog(level, text, txFrame));
  else
    stream->println(text);
}

bool Link::send(size_t length) {
  if (stream == nullptr)
    return false;

  // write() aspetterebbe che si liberi spazio: meglio perdere un frame di
  // telemetria che ritardare il loop.
  if (stream->availableForWrite() < int(length))
    return false;

  stream->write(txFrame, length);
  return true;
}
