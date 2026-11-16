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
  // arm CH5 (payload: roll, pitch, gas, yaw, arm, da 0)
  {"set_channel_map_taer", "FE 05 05 01 02 00 03 04 E3"},
  // SET_CHANNEL_MAP con arm sullo stesso canale del roll: va ignorato
  {"set_channel_map_duplicate", "FE 05 05 00 01 02 03 00 B7"},
  // SET_CHANNEL_MAP con arm sul canale 16 (da 0), che non esiste: va ignorato
  {"set_channel_map_16", "FE 05 05 00 01 02 03 10 E5"},
  // CONFIG: allineamento 3, deadband 5, yaw_deadband 10, canali AETR + arm CH5
  {"config_3_5_10_aetr", "FE 08 86 03 05 0A 00 01 02 03 04 08"},
  // BATTERY: batteria 24350 mV, pin dell'ADC 2213 mV
  {"battery", "FE 04 87 1E 5F A5 08 E1"},
  // Tipo 0x7F, che non esiste, senza payload: il parser lo deve accettare
  // comunque (è chi lo usa a ignorare i tipi che non conosce).
  {"empty_payload_type_7f", "FE 00 7F 16"},
};
// clang-format on

constexpr size_t VECTOR_COUNT = sizeof(VECTORS) / sizeof(VECTORS[0]);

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
