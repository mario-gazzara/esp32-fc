#pragma once
// Frame di riferimento del protocollo, condivisi dai test Unity e doctest.
// Sono stati generati da un encoder Python scritto a parte (non da questo
// codice C++): se i test passano, firmware e backend parlano la stessa lingua.
// Il backend userà gli stessi frame nei suoi test, leggendo questo file.
//
// Formato: una riga per vettore, {"nome", "BYTE IN ESADECIMALE"}.
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace fcp_test {

struct Vector {
  const char *name;
  const char *hex;
};

// clang-format off
constexpr Vector VECTORS[] = {
  // HELLO, versione 1
  {"hello_v1", "FE 01 01 01 5D"},
  // SET_STREAMS: IMU a 100 Hz, RC a 50 Hz
  {"set_streams_100_50", "FE 04 02 64 00 32 00 3A"},
  // INFO: versione 1, firmware "esp32-fc"
  {"info_v1", "FE 09 81 01 65 73 70 33 32 2D 66 63 0C"},
  // IMU: t=123456 us, accel (0, -0.5, 1.0) g, gyro (10, -2.5, 0.25) dps
  {"imu", "FE 1C 82 40 E2 01 00 00 00 00 00 00 00 00 BF 00 00 80 3F 00 00 20 41 00 00 20 C0 00 00 80 3E 3B"},
  // RC: t=1000000 us, canali vedi RC_CHANNELS, 150 frame/s
  {"rc", "FE 26 83 40 42 0F 00 AC 00 E0 03 13 07 E0 03 AC 00 13 07 E0 03 E0 03 00 00 01 00 02 00 03 00 E8 03 D0 07 FF 07 F4 01 96 00 AF"},
  // STATUS: 1000 letture, 3 errori, loop max 420 us, uptime 61000 ms
  {"status", "FE 0A 84 E8 03 03 00 A4 01 48 EE 00 00 8B"},
  // LOG: livello warning (2), testo "gyro 0.5 °/s" (° sono 2 byte in UTF-8)
  {"log_warning", "FE 0E 85 02 67 79 72 6F 20 30 2E 35 20 C2 B0 2F 73 45"},
  // SET_ALIGNMENT: freccia X del chip a sinistra, faccia in su (3)
  {"set_alignment_3", "FE 01 03 03 34"},
  // SET_ALIGNMENT con un valore fuori scala (8): il drone lo deve ignorare
  {"set_alignment_8", "FE 01 03 08 B7"},
  // SET_DEADBAND: deadband 5, yaw_deadband 10
  {"set_deadband_5_10", "FE 02 04 05 0A 88"},
  // SET_DEADBAND con deadband fuori scala (101): il drone lo deve ignorare
  {"set_deadband_101", "FE 02 04 65 00 D4"},
  // SET_CHANNEL_MAP in ordine TAER: roll CH2, pitch CH3, gas CH1, yaw CH4,
  // arm CH5, registrazione CH6 (payload: roll, pitch, gas, yaw, arm,
  // registrazione, da 0)
  {"set_channel_map_taer", "FE 06 05 01 02 00 03 04 05 92"},
  // SET_CHANNEL_MAP con la registrazione sullo stesso canale dell'arm: va
  // ignorato
  {"set_channel_map_duplicate", "FE 06 05 00 01 02 03 04 04 5A"},
  // SET_CHANNEL_MAP con arm sul canale 16 (da 0), che non esiste: va ignorato
  {"set_channel_map_16", "FE 06 05 00 01 02 03 10 05 13"},
  // SET_MOTOR_DIRECTION: M2 (motore 1, da 0) invertito
  {"set_motor_direction_1_reversed", "FE 02 06 01 01 F4"},
  // SET_MOTOR_DIRECTION sul motore 4 (da 0), che non esiste: va ignorato
  {"set_motor_direction_4", "FE 02 06 04 01 D3"},
  // SET_MOTOR_DIRECTION con reversed 2, né normale né invertito: va ignorato
  {"set_motor_direction_reversed_2", "FE 02 06 01 02 5E"},
  // SET_TUNING: roll P 1.5 I 20 D 0.015625 rate 670, pitch P 1.75 I 21
  // D 0.0234375 rate 600, yaw P 1.5 I 20 D 0 rate 400 (payload: per asse P, I,
  // D in float e rate in due byte; valori esatti in float)
  {"set_tuning", "FE 2A 07 00 00 C0 3F 00 00 A0 41 00 00 80 3C 9E 02 00 00 E0 3F 00 00 A8 41 00 00 C0 3C 58 02 00 00 C0 3F 00 00 A0 41 00 00 00 00 90 01 05"},
  // SET_TUNING con P del roll fuori scala (11): va ignorato
  {"set_tuning_p_11", "FE 2A 07 00 00 30 41 00 00 A0 41 00 00 80 3C 9E 02 00 00 E0 3F 00 00 A8 41 00 00 C0 3C 58 02 00 00 C0 3F 00 00 A0 41 00 00 00 00 90 01 C9"},
  // SET_TUNING con D del roll NaN: va ignorato
  {"set_tuning_d_nan", "FE 2A 07 00 00 C0 3F 00 00 A0 41 00 00 C0 7F 9E 02 00 00 E0 3F 00 00 A8 41 00 00 C0 3C 58 02 00 00 C0 3F 00 00 A0 41 00 00 00 00 90 01 55"},
  // SET_TUNING con rate dello yaw fuori scala (2001): va ignorato
  {"set_tuning_rate_2001", "FE 2A 07 00 00 C0 3F 00 00 A0 41 00 00 80 3C 9E 02 00 00 E0 3F 00 00 A8 41 00 00 C0 3C 58 02 00 00 C0 3F 00 00 A0 41 00 00 00 00 D1 07 30"},
  // CONFIG: allineamento 3, deadband 5, yaw_deadband 10, canali AETR + arm CH5
  // + registrazione CH6, taratura come set_tuning
  {"config_3_5_10_aetr_tuning", "FE 33 86 03 05 0A 00 01 02 03 04 05 00 00 C0 3F 00 00 A0 41 00 00 80 3C 9E 02 00 00 E0 3F 00 00 A8 41 00 00 C0 3C 58 02 00 00 C0 3F 00 00 A0 41 00 00 00 00 90 01 71"},
  // BATTERY: batteria 24350 mV, pin dell'ADC 2213 mV
  {"battery", "FE 04 87 1E 5F A5 08 E1"},
  // BLACKBOX_STATUS: registrazione 7, 3650 campioni su 4095, 1000 Hz, ferma
  {"blackbox_status", "FE 09 88 07 00 42 0E FF 0F E8 03 00 C6"},
  // BLACKBOX_READ: registrazione 7, 250 campioni dal 100
  {"blackbox_read", "FE 06 08 07 00 64 00 FA 00 B3"},
  // CALIBRATE_GYRO: nessun payload
  {"calibrate_gyro", "FE 00 09 FC"},
  // CALIBRATE_GYRO con un byte di troppo: va ignorato
  {"calibrate_gyro_1_byte", "FE 01 09 00 D0"},
  // BLACKBOX_DATA: registrazione 7, i campioni 100 e 101 di BLACKBOX_SAMPLES
  {"blackbox_data", "FE 59 89 07 00 64 00 02 40 E2 01 00 D0 07 51 07 B9 00 D6 FF 7B 00 0C FE FF 7F 00 00 00 00 00 00 00 00 F1 FF 00 80 C4 09 00 00 C4 09 88 13 10 27 00 00 28 E6 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 7B"},
  // Tipo 0x7F, che non esiste, senza payload: il parser lo deve accettare
  // comunque (è chi lo usa a ignorare i tipi che non conosce).
  {"empty_payload_type_7f", "FE 00 7F 16"},
};
// clang-format on

constexpr size_t VECTOR_COUNT = sizeof(VECTORS) / sizeof(VECTORS[0]);

// I due campioni del vettore blackbox_data. Nel primo, gyro del pitch e P
// dello yaw sono fuori scala: restano al limite (32767 e -32768), e il motore
// 4 sotto zero resta a 0.
// clang-format off
constexpr float BLACKBOX_SAMPLES[2][20] = {
  // tempo µs, poi roll, pitch, yaw: setpoint, gyro, P, I, D; poi M1-M4
  {123456,
   200.0f, 187.3f, 0.0185f, -0.0042f, 0.0123f,
   -50.0f, 5000.0f, 0.0f, 0.0f, 0.0f,
   0.0f, -1.5f, -4.0f, 0.25f, 0.0f,
   0.25f, 0.5f, 1.0f, -0.1f},
  {124456,
   0, 0, 0, 0, 0,
   0, 0, 0, 0, 0,
   0, 0, 0, 0, 0,
   0, 0, 0, 0},
};
// clang-format on

constexpr uint16_t RC_CHANNELS[16] = {172, 992,  1811, 992,  172, 1811,
                                      992, 992,  0,    1,    2,   3,
                                      1000, 2000, 2047, 500};

// Da "FE 01 ..." a byte. Restituisce quanti byte ha scritto in out.
inline size_t fromHex(const char *hex, uint8_t *out) {
  auto nibble = [](char c) -> int {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
    return -1;
  };

  size_t n = 0;
  for (const char *p = hex; p[0] != '\0';) {
    if (*p == ' ') {
      p++;
      continue;
    }
    out[n++] = uint8_t(nibble(p[0]) * 16 + nibble(p[1]));
    p += 2;
  }
  return n;
}

// Cerca un vettore per nome e lo converte in byte. 0 se non esiste.
inline size_t vectorBytes(const char *name, uint8_t *out) {
  for (const Vector &v : VECTORS)
    if (strcmp(v.name, name) == 0)
      return fromHex(v.hex, out);
  return 0;
}

} // namespace fcp_test
