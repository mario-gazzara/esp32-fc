#include "logger.h"

#include <cstdarg>
#include <cstdio>

using namespace fcp;

namespace {

// Etichetta del livello per le righe di testo.
const char *getLevelName(LogLevel level) {
  switch (level) {
  case LogLevel::Debug:
    return "DEBUG";
  case LogLevel::Info:
    return "INFO";
  case LogLevel::Warning:
    return "AVVISO";
  case LogLevel::Error:
    return "ERRORE";
  }
  return "?";
}

} // namespace

void Logger::write(LogLevel level, const char *format, va_list args) {
  // Più grande del testo massimo di un frame LOG (254 byte): se serve lo
  // taglia encodeLog.
  char text[320];
  vsnprintf(text, sizeof(text), format, args);

  if (link.isConnected())
    link.sendLog(level, text);
  else
    serial.printf("[%s] %s\n", getLevelName(level), text);
}

// I quattro metodi pubblici raccolgono gli argomenti "..." in una va_list e
// la passano a write(): cambia solo il livello.

void Logger::logDebug(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(LogLevel::Debug, format, args);
  va_end(args);
}

void Logger::logInfo(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(LogLevel::Info, format, args);
  va_end(args);
}

void Logger::logWarning(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(LogLevel::Warning, format, args);
  va_end(args);
}

void Logger::logError(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write(LogLevel::Error, format, args);
  va_end(args);
}
