#pragma once
#include <cstdint>

// Tutti i pin dell'ESP32 usati dal firmware.

// Ricevente CRSF su UART2 (pin di default di Serial2).
constexpr int CRSF_RX_PIN = 16; // RX dell'ESP32 <- TX della ricevente
constexpr int CRSF_TX_PIN = 17; // TX dell'ESP32 -> RX della ricevente

// I2C verso l'MPU6500 (pin di default di Wire).
constexpr int I2C_SDA_PIN = 21;
constexpr int I2C_SCL_PIN = 22;

// Partitore della batteria: GPIO34 è sull'ADC1 (funziona con il WiFi acceso)
// ed è solo ingresso.
constexpr uint8_t BATTERY_PIN = 34;

// ESC in DShot, nell'ordine dei motori 1-4.
constexpr uint8_t MOTOR_PINS[] = {32, 33, 25, 26};
