#include "i2c_scanner.h"

int I2cScanner::scan(Print &out) {
  out.println("Scanning I2C bus...");

  int nDevices = 0;

  // Gli indirizzi I2C sono a 7 bit (da 0 a 127); 0 e 127 sono riservati,
  // quindi proviamo da 1 a 126. Un dispositivo presente risponde con l'ACK e
  // endTransmission() restituisce 0.
  for (uint8_t address = 1; address < 127; ++address) {
    wire.beginTransmission(address);
    uint8_t response = wire.endTransmission();

    if (response == 0) {
      out.printf("Found device at address 0x%02X\n", address);
      nDevices++;
    }
  }

  out.printf("Total devices found: %d\n", nDevices);
  return nDevices;
}
