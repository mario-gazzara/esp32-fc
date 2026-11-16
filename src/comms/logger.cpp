#include "logger.h"

#include <cstdarg>
#include <cstdio>

namespace {

// Etichetta del livello per le righe di testo.
const char *getLevelName(fcp::LogLevel level) {
  switch (level) {
  case fcp::LogLevel::Debug:
    return "DEBUG";
  case fcp::LogLevel::Info:
    return "INFO";
  case fcp::LogLevel::Warning:
    return "AVVISO";
  case fcp::LogLevel::Error:
    return "ERRORE";
  }
  return "?";
}

} // namespace

void Logger::begin(Stream &serial, Link &link) {
  this->serial = &serial;
  this->link = &link;
}

void Logger::write(fcp::LogLevel level, const char *format, va_list args) {
  // Più grande del testo massimo di un frame LOG (254 byte): se serve lo
  // taglia encodeLog.
  char text[320];
  vsnprintf(text, sizeof(text), format, args);

  if (link != nullptr && link->isConnected()) {
    link->sendLog(level, text);
  } else if (serial != nullptr) {
    serial->printf("[%s] %s\n", getLevelName(level), text);
  }
}

// I quattro metodi pubblici raccolgono gli argomenti "..." in una va_list e
// la passano a write(): cambia solo il livello.

void Logger::logDebug(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(fcp::LogLevel::Debug, format, args);
  va_end(args);
}

void Logger::logInfo(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(fcp::LogLevel::Info, format, args);
  va_end(args);
}

void Logger::logWarning(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(fcp::LogLevel::Warning, format, args);
  va_end(args);
}

void Logger::logError(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(fcp::LogLevel::Error, format, args);
  va_end(args);
}
