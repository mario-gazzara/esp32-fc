#pragma once
#include <Arduino.h>

// Lettura della tensione batteria tramite partitore.
// R1 = 100k verso la batteria, R2 = 10k verso massa, nodo centrale su GPIO34
// (ADC1_CH6). L'attenuazione predefinita dell'ADC su Arduino-ESP32 copre circa
// 0-3,1 V, quindi non serve configurarla.
class BatteryMonitor {
public:
  // divider = (R1 + R2) / R2. Parte da 11, poi lo sostituisci con il valore
  // calibrato.
  BatteryMonitor(uint8_t pin, float divider) : pin_(pin), divider_(divider) {}

  void begin() { pinMode(pin_, INPUT); }

  // Da chiamare a ogni giro del loop: misura solo ogni PERIOD_MS, quindi non
  // rallenta il resto.
  void update() {
    uint32_t now = millis();
    if (now - lastMs_ < PERIOD_MS)
      return;
    lastMs_ = now;

    // Media di più letture per ridurre il rumore (manca ancora il condensatore
    // da 100 nF).
    uint32_t sum = 0;
    for (uint8_t i = 0; i < SAMPLES; i++) {
      sum += analogReadMilliVolts(
          pin_); // millivolt sul pin, con la calibrazione di fabbrica
    }
    pinMilliVolts_ = sum / (float)SAMPLES;

    // Dalla tensione sul pin alla tensione della batteria.
    float v = pinMilliVolts_ * divider_ / 1000.0f;

    // Filtro passa-basso: la batteria cambia lentamente, quindi le variazioni
    // veloci sono rumore.
    voltage_ =
        (voltage_ == 0.0f) ? v : voltage_ + FILTER_ALPHA * (v - voltage_);
  }

  float getVoltage() const { return voltage_; } // volt della batteria, filtrati
  float getPinMilliVolts() const {
    return pinMilliVolts_;
  } // millivolt sul pin, servono per calibrare

private:
  static constexpr uint8_t SAMPLES = 16;
  static constexpr uint32_t PERIOD_MS = 100;
  static constexpr float FILTER_ALPHA = 0.1f;

  uint8_t pin_;
  float divider_;
  uint32_t lastMs_ = 0;
  float pinMilliVolts_ = 0.0f;
  float voltage_ = 0.0f;
};
