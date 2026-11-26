#pragma once
#include <cstdint>

// Interfaccia di un motore, indipendente dal protocollo dell'ESC (DShot,
// PWM, Oneshot...). Chi comanda i motori (main.cpp, un domani il mixer) usa
// solo questi metodi e non sa come arrivano all'ESC.
//
// È una classe astratta: i metodi "= 0" non hanno codice qui, li scrive
// ogni protocollo (es. Dshot). Non si può creare un Motor, solo un Dshot.
//
//   Dshot dshot(32, DshotSpeed::DShot300);
//   Motor &motor = dshot;   // da qui in poi lo si usa come Motor
//   motor.setThrottle(150);
class Motor {
public:
  // Valore massimo di setThrottle(), uguale per tutti i protocolli.
  static constexpr uint16_t THROTTLE_MAX = 2000;

  // virtual: distruggendo un Dshot tramite un Motor si chiama comunque il
  // distruttore giusto.
  virtual ~Motor() = default;

  // Prepara l'uscita verso l'ESC. false = non è stato possibile.
  virtual bool begin() = 0;

  // Motore fermo.
  virtual void stop() = 0;

  // Gas da 0 a THROTTLE_MAX: 0 = fermo, 1 = minimo, THROTTLE_MAX = massimo.
  // Valori più alti vengono limitati a THROTTLE_MAX.
  virtual void setThrottle(uint16_t throttle) = 0;

  // Gas da 0.0 a 1.0, come lo dà il mixer: 0.0 = minimo da armato (IDLE),
  // 1.0 = THROTTLE_MAX. Non ferma mai il motore: per quello c'è stop().
  // Ritorna il gas mandato, da 0 a THROTTLE_MAX.
  uint16_t setNormalizedThrottle(float throttle);

private:
  // Gas minimo da armato, frazione di THROTTLE_MAX: 5.5% come Betaflight.
  static constexpr float IDLE = 0.055f;
};
