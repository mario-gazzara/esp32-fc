#include "dshot.h"

// Tempi di un bit DShot: un bit 1 sta alto per il 75% del bit, un bit 0 per
// il 37,5%; il resto del bit sta basso. Con l'RMT a 40 MHz un tick = 25 ns.
//
//   DShot300: bit 3,33 us = 133 tick, T1H 2,5 us = 100, T0H 1,25 us = 50
//   DShot600: bit 1,67 us =  67 tick, T1H 1,25 us =  50, T0H 0,625 us = 25
Dshot::Dshot(uint8_t pin, DshotSpeed speed) : pin(pin) {
  switch (speed) {
  case DshotSpeed::DShot300:
    bitTicks = 133;
    t1hTicks = 100;
    t0hTicks = 50;
    supported = true;
    break;
  case DshotSpeed::DShot600:
    bitTicks = 67;
    t1hTicks = 50;
    t0hTicks = 25;
    supported = true;
    break;
  default: // DShot150 e DShot1200: non ancora implementate
    supported = false;
    break;
  }
}

bool Dshot::begin() {
  if (!supported)
    return false;

  return rmtInit(pin, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, RMT_FREQ_HZ);
}

uint32_t Dshot::getFrameNs() const {
  // 1 tick = 1e9 / 40 MHz = 25 ns
  return 16UL * bitTicks * (1000000000UL / RMT_FREQ_HZ);
}

uint16_t Dshot::buildFrame(uint16_t value, bool telemetry) {
  if (value > 2047)
    value = 2047;

  uint16_t data = (value << 1) | (telemetry ? 1 : 0);
  uint16_t checksum = (data ^ (data >> 4) ^ (data >> 8)) & 0x0F;

  return (data << 4) | checksum;
}

void Dshot::buildRmtSymbols(uint16_t frame, rmt_data_t symbols[16]) const {
  // Un simbolo RMT per bit: prima alto, poi basso per il resto del bit.
  for (int i = 0; i < 16; i++) {
    bool bit = (frame >> (15 - i)) & 1; // si parte dal bit 15
    uint16_t high = bit ? t1hTicks : t0hTicks;

    symbols[i].level0 = 1;
    symbols[i].duration0 = high;
    symbols[i].level1 = 0;
    symbols[i].duration1 = bitTicks - high;
  }
}

void Dshot::send(uint16_t value, bool telemetry) {
  // Il frame precedente (27-53 us) sta ancora uscendo: si salta questo,
  // invece di aspettare o di cambiare i simboli mentre l'RMT li legge.
  if (!rmtTransmitCompleted(pin))
    return;

  uint16_t frame = buildFrame(value, telemetry);
  buildRmtSymbols(frame, symbols);
  rmtWriteAsync(pin, symbols, 16); // torna subito, l'RMT trasmette da solo
}

void Dshot::stop() { send(0, false); }

void Dshot::setThrottle(uint16_t throttle) {
  if (throttle == 0) {
    stop();
    return;
  }

  if (throttle > THROTTLE_MAX)
    throttle = THROTTLE_MAX;

  send(throttle + 47, false); // 1..2000 -> 48..2047
}

void Dshot::arm(Dshot motors[], size_t count, uint32_t durationMs) {
  uint32_t start = millis();
  while (millis() - start < durationMs) {
    for (size_t m = 0; m < count; m++)
      motors[m].stop();
    delayMicroseconds(1000);
  }
}

void Dshot::sendCommand(uint8_t command) {
  // I comandi si mandano con il bit di telemetria a 1, come fa Betaflight.
  for (int i = 0; i < COMMAND_REPEATS; i++) {
    send(command, true);
    delayMicroseconds(1000);
  }
}

void Dshot::beep(uint8_t tone) {
  if (tone < 1)
    tone = 1;
  if (tone > 5)
    tone = 5;
  sendCommand(CMD_BEEP_1 + tone - 1);
}

void Dshot::setDirection(bool reversed) {
  sendCommand(reversed ? CMD_SPIN_DIRECTION_REVERSED
                       : CMD_SPIN_DIRECTION_NORMAL);
}

void Dshot::saveSettings() { sendCommand(CMD_SAVE_SETTINGS); }
