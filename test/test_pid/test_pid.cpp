// Test Unity del PID. Gira sia in locale (pio test -e native) sia sulla
// scheda (pio test -e esp32dev). Stessi casi di test_host/test_pid.cpp.
#include <unity.h>

#include "pid.h"

static constexpr float DT = 0.001f; // 1 kHz, come il loop del drone

// Limiti larghi, per vedere i termini senza tagli.
static Pid makePid() { return Pid(1.0f, 1.0f, 100.0f); }

void setUp() {}
void tearDown() {}

void test_p_is_kp_times_error() {
  Pid pid = makePid();
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.1f,
                           pid.update(100.0f, 0.0f, DT, {0.001f, 0, 0}));
}

void test_i_grows_with_lasting_error() {
  // 10 °/s per 0.1 s = 1° di errore accumulato.
  Pid pid = makePid();
  float out = 0;
  for (int i = 0; i < 100; i++)
    out = pid.update(10.0f, 0.0f, DT, {0, 0.01f, 0});
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.01f, out);
}

void test_i_stops_at_limit() {
  Pid pid(0.2f, 1.0f, 100.0f);
  float out = 0;
  for (int i = 0; i < 1000; i++)
    out = pid.update(100.0f, 0.0f, DT, {0, 1.0f, 0});
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.2f, out);
}

void test_changing_ki_does_not_jump() {
  Pid pid = makePid();
  for (int i = 0; i < 100; i++)
    pid.update(10.0f, 0.0f, DT, {0, 0.01f, 0});
  // Senza errore il termine I resta com'era, anche con ki doppio.
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.01f,
                           pid.update(0.0f, 0.0f, DT, {0, 0.02f, 0}));
}

void test_d_first_call_has_no_previous_measurement() {
  Pid pid = makePid();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, pid.update(0.0f, 50.0f, DT, {0, 0, 1.0f}));
}

void test_d_ignores_stick_jump() {
  Pid pid = makePid();
  pid.update(0.0f, 0.0f, DT, {0, 0, 1.0f});
  TEST_ASSERT_EQUAL_FLOAT(0.0f, pid.update(500.0f, 0.0f, DT, {0, 0, 1.0f}));
}

void test_d_brakes_rotation_filtered() {
  // Da 0 a 10 °/s in 1 ms: -10000 °/s². Il filtro a 100 Hz ne lascia passare
  // il 38.6% al primo giro.
  Pid pid = makePid();
  pid.update(0.0f, 0.0f, DT, {0, 0, 0.0001f});
  TEST_ASSERT_FLOAT_WITHIN(0.0005f, -0.3859f,
                           pid.update(0.0f, 10.0f, DT, {0, 0, 0.0001f}));
}

void test_output_stays_within_limit() {
  Pid pid(1.0f, 0.5f, 100.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.5f, pid.update(100.0f, 0.0f, DT, {1.0f, 0, 0}));
  TEST_ASSERT_EQUAL_FLOAT(-0.5f, pid.update(-100.0f, 0.0f, DT, {1.0f, 0, 0}));
}

void test_reset_integral_clears_only_i() {
  Pid pid = makePid();
  for (int i = 0; i < 100; i++)
    pid.update(10.0f, 0.0f, DT, {0, 0.01f, 0});
  pid.resetIntegral();
  TEST_ASSERT_EQUAL_FLOAT(0.0f, pid.update(0.0f, 0.0f, DT, {0, 0.01f, 0}));
}

void test_reset_starts_over() {
  Pid pid = makePid();
  for (int i = 0; i < 100; i++)
    pid.update(10.0f, float(i), DT, {0, 0.01f, 0.0001f});
  pid.reset();
  // Niente I e niente D: la misura precedente è dimenticata.
  TEST_ASSERT_EQUAL_FLOAT(0.0f,
                          pid.update(0.0f, 500.0f, DT, {0, 0, 0.0001f}));
}

void test_terms_before_the_limit() {
  Pid pid(1.0f, 0.5f, 100.0f);
  pid.update(0.0f, 0.0f, DT, {0.01f, 0.01f, 0.0001f});
  float out = pid.update(100.0f, 10.0f, DT, {0.01f, 0.01f, 0.0001f});

  PidTerms terms = pid.getTerms();
  TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.9f, terms.p);    // 0.01 × 90 °/s
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.0009f, terms.i); // 0.01 × 90 × 1 ms
  TEST_ASSERT_FLOAT_WITHIN(0.0005f, -0.3859f, terms.d);
  TEST_ASSERT_EQUAL_FLOAT(0.5f, out); // la somma, tagliata al limite
}

void test_invalid_dt_gives_zero() {
  Pid pid = makePid();
  TEST_ASSERT_EQUAL_FLOAT(0.0f,
                          pid.update(100.0f, 0.0f, 0.0f, {1.0f, 1.0f, 1.0f}));
}

// ---------- runner ----------

static int runAllTests() {
  UNITY_BEGIN();
  RUN_TEST(test_p_is_kp_times_error);
  RUN_TEST(test_i_grows_with_lasting_error);
  RUN_TEST(test_i_stops_at_limit);
  RUN_TEST(test_changing_ki_does_not_jump);
  RUN_TEST(test_d_first_call_has_no_previous_measurement);
  RUN_TEST(test_d_ignores_stick_jump);
  RUN_TEST(test_d_brakes_rotation_filtered);
  RUN_TEST(test_output_stays_within_limit);
  RUN_TEST(test_reset_integral_clears_only_i);
  RUN_TEST(test_reset_starts_over);
  RUN_TEST(test_terms_before_the_limit);
  RUN_TEST(test_invalid_dt_gives_zero);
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
