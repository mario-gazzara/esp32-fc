# MPU6500

Driver per l'IMU **MPU6500** (accelerometro + giroscopio) collegata in I2C
all'ESP32. Il modulo usato è un "MPU-92/65": WHO_AM_I risponde `0x70`, quindi
è un MPU6500 (senza magnetometro).

Il driver è diviso in due librerie:

| Libreria           | Contenuto                                                                                                    | Dipende da Arduino? |
| ------------------ | ------------------------------------------------------------------------------------------------------------ | ------------------- |
| `lib/mpu6500`      | Classe `Mpu6500`: parla con il sensore via `Wire` (WHO_AM_I, sveglia, configurazione, lettura, calibrazione) | Sì                  |
| `lib/mpu6500_math` | Conti puri: dai 14 byte ai valori a 16 bit, conversione in g e °/s, media della calibrazione, tipo `Vec3`    | No                  |

La divisione serve per i test. PlatformIO compila una libreria per intero e
`Wire` esiste solo sull'ESP32: tenendo i conti in una libreria a parte,
`pio test -e native` (e `make -C test_host test`) li compila ed esegue sul Mac.

## Configurazione impostata da `begin()`

- Giroscopio ±2000 °/s (16.4 conteggi = 1 °/s), filtro passa-basso ~184 Hz
- Accelerometro ±16 g (2048 conteggi = 1 g), filtro passa-basso ~41 Hz
- 1000 misure al secondo

## Uso

```cpp
#include <Wire.h>
#include "mpu6500.h"

Mpu6500 imu;

void setup() {
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ); // SDA, SCL, 400 kHz

  if (!imu.begin(Wire)) {
    // Non risponde: controllare fili e alimentazione (imu.whoAmI())
  }
  imu.calibrateGyro(); // sensore FERMO per ~1 secondo
}

void loop() {
  if (imu.read()) {
    Vec3 a = imu.accel(); // g
    Vec3 g = imu.gyro();  // °/s, offset della calibrazione già tolto
  }
}
```

La classe non stampa niente sulla seriale: ogni funzione restituisce
`true`/`false` e decide chi la usa cosa fare.
