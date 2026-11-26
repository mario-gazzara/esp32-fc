#pragma once

// I tre guadagni di un asse, nelle unità del PID.
struct PidGains {
  float kp; // uscita per °/s di errore
  float ki; // uscita per ° di errore accumulato (°/s per secondo)
  float kd; // uscita per °/s² di accelerazione angolare
};

// I tre termini dell'ultima uscita, prima del limite.
struct PidTerms {
  float p, i, d;
};

// Il PID di un asse: setpoint e misura in °/s, uscita in frazione di motore
// per il mixer.
//
//   Pid roll(0.4f, 0.5f, 100.0f);
//   float correction = roll.update(setpoint, gyro.x, 0.001f, gains);
class Pid {
public:
  // integralLimit e outputLimit nella scala dell'uscita; dCutoffHz: frequenza
  // del filtro passa-basso sul D.
  Pid(float integralLimit, float outputLimit, float dCutoffHz)
      : integralLimit(integralLimit), outputLimit(outputLimit),
        dCutoffHz(dCutoffHz) {}

  // dt: secondi dall'ultima chiamata. Uscita entro ±outputLimit.
  float update(float setpoint, float measurement, float dt,
               const PidGains &gains);

  // Da disarmato: si riparte da zero, come appena acceso.
  void reset();

  // Con il drone a terra: niente errore accumulato da portarsi al decollo.
  void resetIntegral() { iTerm = 0.0f; }

  // Per la registrazione: chi ha fatto cosa nell'ultima update().
  PidTerms getTerms() const { return {pTerm, iTerm, dTerm}; }

private:
  float integralLimit;
  float outputLimit;
  float dCutoffHz;

  // Il termine I con ki già dentro: cambiare I dall'interfaccia cambia solo
  // quanto cresce da lì in poi, l'uscita non salta.
  float iTerm = 0.0f;
  float pTerm = 0.0f;
  float dTerm = 0.0f;
  float dFiltered = 0.0f;
  float previousMeasurement = 0.0f;
  bool hasPrevious = false;
};
