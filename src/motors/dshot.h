#pragma once
#include <Arduino.h>
#include <cstddef>
#include <cstdint>

#include "motor.h"

// Velocità DShot: il numero è in kbit/s (DShot300 = 300000 bit al secondo).
// Per ora sono implementate solo DShot300 e DShot600: con le altre begin()
// restituisce false.
enum class DshotSpeed : uint16_t {
  DShot150 = 150,
  DShot300 = 300,
  DShot600 = 600,
  DShot1200 = 1200,
};

// Un ESC comandato in DShot su un pin dell'ESP32, tramite l'RMT. Implementa
// l'interfaccia Motor (begin, stop, setThrottle); in più ha i comandi che
// esistono solo in DShot (beep, verso di rotazione, salvataggio).
//
//   Dshot motor(32, DshotSpeed::DShot300);
//
//   void setup() { motor.begin(); }
//   void loop() {
//     motor.setThrottle(200);  // da chiamare di continuo
//     delayMicroseconds(1000);
//   }
//
// L'ESC deve ricevere frame di continuo (anche solo stop()): se il segnale
// si interrompe ferma il motore e si disarma.
//
// Non stampa niente sulla seriale: decide main.cpp cosa scrivere.
class Dshot : public Motor {
public:
  // L'RMT conta a 40 MHz: un tick dura 25 ns.
  static constexpr uint32_t RMT_FREQ_HZ = 40000000;

  // Il costruttore calcola i tempi della velocità scelta, ma non tocca il
  // pin: lo configura begin().
  Dshot(uint8_t pin, DshotSpeed speed);

  // Configura il canale RMT sul pin. false = velocità non ancora supportata
  // oppure RMT non disponibile (es. pin sbagliato).
  bool begin() override;

  // --- Gas ---

  // Motore fermo (valore DShot 0). È anche il segnale che arma l'ESC.
  void stop() override;

  // Gas da 0 a THROTTLE_MAX (2000), vedi Motor. I valori DShot da 1 a 47
  // sono comandi, quindi qui non si possono mandare per sbaglio: 1..2000
  // diventa 48..2047.
  void setThrottle(uint16_t throttle) override;

  // Arma gli ESC: manda stop() a tutti i motori per durationMs millisecondi
  // (bloccante). Dopo bisogna continuare a mandare frame senza pause lunghe.
  //
  //   Dshot motors[] = {Dshot(32, s), Dshot(33, s), Dshot(25, s), Dshot(26, s)};
  //   Dshot::arm(motors, 4);
  static void arm(Dshot motors[], size_t count, uint32_t durationMs = 3000);

  // --- Comandi (solo a motore fermo, l'ESC li ignora mentre gira) ---

  // Fa suonare il motore: tone da 1 (più basso) a 5 (più alto). Il beep dura
  // ~250 ms: nel frattempo continuare a mandare stop(), senza altri comandi.
  void beep(uint8_t tone);

  // Senso di rotazione: false = normale, true = invertito. Vale subito, ma
  // si perde allo spegnimento finché non si chiama saveSettings().
  void setDirection(bool reversed);

  // Salva nella memoria dell'ESC le impostazioni cambiate con i comandi.
  void saveSettings();

  // --- Tempi calcolati per la velocità scelta (in tick da 25 ns) ---

  uint16_t getBitTicks() const { return bitTicks; } // durata di un bit
  uint16_t getT1hTicks() const { return t1hTicks; } // parte alta di un bit 1
  uint16_t getT0hTicks() const { return t0hTicks; } // parte alta di un bit 0
  uint32_t getFrameNs() const; // durata dei 16 bit, in ns

  // Costruisce i 16 bit di un frame: 11 bit di valore, 1 di telemetria e 4
  // di checksum. value: 0 = stop, 1-47 = comandi, 48-2047 = gas.
  static uint16_t buildFrame(uint16_t value, bool telemetry);

  // Trasforma i 16 bit di un frame in 16 simboli RMT (uno per bit: alto per
  // T1H o T0H, poi basso per il resto del bit), con i tempi della velocità
  // scelta. symbols è un array di 16 elementi riempito dal metodo.
  void buildRmtSymbols(uint16_t frame, rmt_data_t symbols[16]) const;

private:
  // Codici dei comandi DShot che usiamo.
  enum Command : uint8_t {
    CMD_BEEP_1 = 1, // 1..5 = beep 1..5
    CMD_SPIN_DIRECTION_NORMAL = 7,
    CMD_SPIN_DIRECTION_REVERSED = 8,
    CMD_SAVE_SETTINGS = 12,
  };

  // L'ESC esegue un comando solo se lo riceve più volte di fila.
  static constexpr int COMMAND_REPEATS = 10;

  // Manda un frame con il valore DShot indicato (0..2047), senza aspettare
  // che sia uscito: i 4 motori trasmettono in parallelo.
  void send(uint16_t value, bool telemetry);

  // Manda un comando COMMAND_REPEATS volte, uno ogni ms (bloccante, ~10 ms).
  void sendCommand(uint8_t command);

  uint8_t pin;
  // L'ultimo frame: l'RMT lo legge mentre trasmette, quindi non può stare
  // sullo stack di send().
  rmt_data_t symbols[16];
  bool supported = false; // false se la velocità non è implementata
  uint16_t bitTicks = 0;
  uint16_t t1hTicks = 0;
  uint16_t t0hTicks = 0;
};
