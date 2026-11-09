#pragma once
#include <Print.h>
#include <Wire.h>

// Strumento di debug: prova tutti gli indirizzi del bus I2C e scrive quelli a
// cui risponde un dispositivo. Utile quando un sensore non risponde: si vede
// subito se è proprio assente (fili, alimentazione) o se sta a un indirizzo
// diverso da quello atteso (es. MPU6500 a 0x69 invece di 0x68).
//
// Uso: I2cScanner(Wire).scan(Serial);
class I2cScanner {
public:
  // explicit: niente conversioni automatiche da TwoWire a I2cScanner, lo
  // scanner si crea solo scrivendolo esplicitamente.
  explicit I2cScanner(TwoWire &wire) : wire(wire) {}

  // Scrive il risultato su "out": Serial, ma anche qualsiasi altra uscita di
  // tipo Print (Serial2, un display, ...). Restituisce quanti dispositivi ha
  // trovato.
  int scan(Print &out);

private:
  TwoWire &wire;
};
