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

  // Da chiamare a ogni giro del loop. Una lettura ogni SAMPLE_MS e la media
  // ogni SAMPLES letture: una lettura dura ~50 µs, tutte di fila facevano
  // saltare un giro del controllo.
  void update() {
    uint32_t now = millis();
    if (now - lastMs_ < SAMPLE_MS)
      return;
    lastMs_ = now;

    // Media di più letture per ridurre il rumore (manca ancora il condensatore
    // da 100 nF). Millivolt sul pin, con la calibrazione di fabbrica.
    sum_ += analogReadMilliVolts(pin_);
    if (++count_ < SAMPLES)
      return;

    pinMilliVolts_ = sum_ / (float)SAMPLES;
    sum_ = 0;
    count_ = 0;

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
  static constexpr uint32_t SAMPLE_MS = 6; // 16 letture: una misura ogni ~100 ms
  static constexpr float FILTER_ALPHA = 0.1f;

  uint8_t pin_;
  float divider_;
  uint32_t lastMs_ = 0;
  uint32_t sum_ = 0;
  uint8_t count_ = 0;
  float pinMilliVolts_ = 0.0f;
  float voltage_ = 0.0f;
};
