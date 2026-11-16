// Test Unity della libreria interval. Gira sia in locale
// (pio test -e native) sia sulla scheda (pio test -e esp32dev).
#include <unity.h>

#include <cstdint>

#include "interval.h"

void setUp() {}
void tearDown() {}

void test_first_call_after_boot_is_ready() {
  // Il primo loop() arriva dopo setup() (calibrazione inclusa): deve scattare
  // subito, senza aspettare un altro periodo.
  Interval t(1000);
  TEST_ASSERT_TRUE(t.isReady(1500000));
}

void test_not_ready_before_period() {
  Interval t(1000);
  TEST_ASSERT_TRUE(t.isReady(5000));
  TEST_ASSERT_FALSE(t.isReady(5001));
  TEST_ASSERT_FALSE(t.isReady(5999));
  TEST_ASSERT_TRUE(t.isReady(6000));
}

void test_ready_once_per_period() {
  // Il loop() gira molto più veloce del periodo: controllando ogni µs per
  // 5 ms, un timer da 1 ms deve scattare esattamente 5 volte.
  Interval t(1000);
  int count = 0;
  for (uint32_t now = 5000; now < 10000; now++) {
    if (t.isReady(now))
      count++;
  }
  TEST_ASSERT_EQUAL_INT(5, count);
}

void test_small_delay_does_not_accumulate() {
  // Un controllo arriva 30 µs in ritardo: il periodo dopo deve comunque
  // scadere a 7000, non a 7030.
  Interval t(1000);
  TEST_ASSERT_TRUE(t.isReady(5000));
  TEST_ASSERT_TRUE(t.isReady(6030));
  TEST_ASSERT_TRUE(t.isReady(7000));
}

void test_far_behind_resyncs_instead_of_burst() {
  // Il loop() resta bloccato 50 ms (es. timeout I2C): scatta una volta sola e
  // riparte da lì, invece di scattare 50 volte di fila per recuperare.
  Interval t(1000);
  TEST_ASSERT_TRUE(t.isReady(5000));
  TEST_ASSERT_TRUE(t.isReady(55000));
  TEST_ASSERT_FALSE(t.isReady(55000));
  TEST_ASSERT_FALSE(t.isReady(55999));
  TEST_ASSERT_TRUE(t.isReady(56000));
}

void test_works_across_micros_wraparound() {
  // micros() è un uint32_t: dopo ~71 minuti passa da 4294967295 a 0.
  Interval t(1000);
  uint32_t start = UINT32_MAX - 999; // 1000 µs prima del giro
  TEST_ASSERT_TRUE(t.isReady(start));
  TEST_ASSERT_FALSE(t.isReady(UINT32_MAX));
  TEST_ASSERT_TRUE(t.isReady(0)); // start + 1000, dopo il giro
  TEST_ASSERT_FALSE(t.isReady(999));
  TEST_ASSERT_TRUE(t.isReady(1000));
}

// ---------- runner ----------

static int runAllTests() {
  UNITY_BEGIN();
  RUN_TEST(test_first_call_after_boot_is_ready);
  RUN_TEST(test_not_ready_before_period);
  RUN_TEST(test_ready_once_per_period);
  RUN_TEST(test_small_delay_does_not_accumulate);
  RUN_TEST(test_far_behind_resyncs_instead_of_burst);
  RUN_TEST(test_works_across_micros_wraparound);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000); // tempo al monitor seriale di agganciarsi
  runAllTests();
}
void loop() {}
#else
int main(int, char **) { return runAllTests(); }
#endif
