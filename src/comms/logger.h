#pragma once
#include <Arduino.h>

#include "fc_link.h"
#include "fc_protocol.h"

// L'unico punto da cui il firmware scrive messaggi. Chi lo usa sceglie solo
// il livello; dove va il messaggio lo decide il Logger:
//
//   - interfaccia web collegata: frame LOG, finisce nella sua console
//   - nessuno collegato: riga di testo sulla Serial, per il monitor di
//     PlatformIO, con il livello davanti ("[ERRORE] ...")
//
//   Logger logger;
//   logger.begin(Serial, pcLink);
//   logger.logError("MPU6500 non risponde (WHO_AM_I=0x%02X)", id);
//
// I metodi funzionano come printf.
class Logger {
public:
  // serial: dove scrivere il testo. link: il collegamento con l'interfaccia.
  void begin(Stream &serial, Link &link);

  // (format, 2, 3): il compilatore controlla formato e argomenti come per
  // printf. Il primo parametro nascosto è "this", per questo si parte da 2.
  void logDebug(const char *format, ...) __attribute__((format(printf, 2, 3)));
  void logInfo(const char *format, ...) __attribute__((format(printf, 2, 3)));
  void logWarning(const char *format, ...)
      __attribute__((format(printf, 2, 3)));
  void logError(const char *format, ...) __attribute__((format(printf, 2, 3)));

private:
  // Compone il testo e lo manda dove serve.
  void write(fcp::LogLevel level, const char *format, va_list args);

  Stream *serial = nullptr;
  Link *link = nullptr;
};
