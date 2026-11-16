#pragma once
#include <cstdint>

// Dice quando è passato un intervallo di tempo, da usare nel loop():
//
//   Interval imuTimer(1000); // ogni 1000 µs
//
//   void loop() {
//     if (imuTimer.isReady(micros())) { ... }
//   }
//
// Il tempo arriva da fuori (micros() sull'ESP32), così la classe non dipende
// da Arduino e si può testare in locale passando i tempi che vogliamo.
class Interval {
public:
  // explicit: niente conversioni automatiche da numero a Interval, il
  // temporizzatore si crea solo scrivendolo esplicitamente.
  explicit Interval(uint32_t periodUs) : periodUs(periodUs) {}

  // true una volta per ogni periodo, false altrimenti.
  //
  // La frequenza resta fissa: se un controllo arriva qualche µs in ritardo, il
  // ritardo non si trascina sui periodi successivi. Se invece siamo rimasti
  // indietro di più di un periodo intero (es. una lettura I2C bloccata per
  // 50 ms) si riparte da adesso, invece di recuperare con tante volte di fila.
  bool isReady(uint32_t nowUs);

private:
  uint32_t periodUs;
  uint32_t lastUs = 0; // inizio del periodo in corso
};
