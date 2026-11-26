// Test doctest del PID, pensati per girare e debuggare in locale:
// `make -C test_host test`. Stessi casi dei test Unity in test/test_pid.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "pid.h"

namespace {

constexpr float DT = 0.001f; // 1 kHz, come il loop del drone

// Limiti larghi, per vedere i termini senza tagli.
Pid makePid() { return Pid(1.0f, 1.0f, 100.0f); }

} // namespace

TEST_SUITE("Pid") {
  TEST_CASE("P: l'uscita è kp per l'errore") {
    Pid pid = makePid();
    CHECK(pid.update(100.0f, 0.0f, DT, {0.001f, 0, 0}) ==
          doctest::Approx(0.1f));
  }

  TEST_CASE("I: cresce con l'errore che dura nel tempo") {
    // 10 °/s per 0.1 s = 1° di errore accumulato.
    Pid pid = makePid();
    float out = 0;
    for (int i = 0; i < 100; i++)
      out = pid.update(10.0f, 0.0f, DT, {0, 0.01f, 0});
    CHECK(out == doctest::Approx(0.01f));
  }

  TEST_CASE("I: si ferma al limite") {
    Pid pid(0.2f, 1.0f, 100.0f);
    float out = 0;
    for (int i = 0; i < 1000; i++)
      out = pid.update(100.0f, 0.0f, DT, {0, 1.0f, 0});
    CHECK(out == doctest::Approx(0.2f));
  }

  TEST_CASE("I: cambiare ki non fa saltare l'uscita") {
    Pid pid = makePid();
    for (int i = 0; i < 100; i++)
      pid.update(10.0f, 0.0f, DT, {0, 0.01f, 0});
    // Senza errore il termine I resta com'era, anche con ki doppio.
    CHECK(pid.update(0.0f, 0.0f, DT, {0, 0.02f, 0}) ==
          doctest::Approx(0.01f));
  }

  TEST_CASE("D: la prima chiamata non ha una misura precedente") {
    Pid pid = makePid();
    CHECK(pid.update(0.0f, 50.0f, DT, {0, 0, 1.0f}) == 0.0f);
  }

  TEST_CASE("D: non reagisce al salto dello stick") {
    Pid pid = makePid();
    pid.update(0.0f, 0.0f, DT, {0, 0, 1.0f});
    CHECK(pid.update(500.0f, 0.0f, DT, {0, 0, 1.0f}) == 0.0f);
  }

  TEST_CASE("D: frena la rotazione, filtrato") {
    // Da 0 a 10 °/s in 1 ms: -10000 °/s². Il filtro a 100 Hz ne lascia
    // passare il 38.6% al primo giro.
    Pid pid = makePid();
    pid.update(0.0f, 0.0f, DT, {0, 0, 0.0001f});
    CHECK(pid.update(0.0f, 10.0f, DT, {0, 0, 0.0001f}) ==
          doctest::Approx(-0.3859f).epsilon(0.001));
  }

  TEST_CASE("l'uscita resta entro il limite") {
    Pid pid(1.0f, 0.5f, 100.0f);
    CHECK(pid.update(100.0f, 0.0f, DT, {1.0f, 0, 0}) == 0.5f);
    CHECK(pid.update(-100.0f, 0.0f, DT, {1.0f, 0, 0}) == -0.5f);
  }

  TEST_CASE("resetIntegral azzera solo l'I") {
    Pid pid = makePid();
    for (int i = 0; i < 100; i++)
      pid.update(10.0f, 0.0f, DT, {0, 0.01f, 0});
    pid.resetIntegral();
    CHECK(pid.update(0.0f, 0.0f, DT, {0, 0.01f, 0}) == 0.0f);
  }

  TEST_CASE("reset riparte come appena acceso") {
    Pid pid = makePid();
    for (int i = 0; i < 100; i++)
      pid.update(10.0f, float(i), DT, {0, 0.01f, 0.0001f});
    pid.reset();
    // Niente I e niente D: la misura precedente è dimenticata.
    CHECK(pid.update(0.0f, 500.0f, DT, {0, 0, 0.0001f}) == 0.0f);
  }

  TEST_CASE("i termini separati, prima del limite") {
    Pid pid(1.0f, 0.5f, 100.0f);
    pid.update(0.0f, 0.0f, DT, {0.01f, 0.01f, 0.0001f});
    float out = pid.update(100.0f, 10.0f, DT, {0.01f, 0.01f, 0.0001f});

    PidTerms terms = pid.getTerms();
    CHECK(terms.p == doctest::Approx(0.9f));    // 0.01 × 90 °/s
    CHECK(terms.i == doctest::Approx(0.0009f)); // 0.01 × 90 × 1 ms
    CHECK(terms.d == doctest::Approx(-0.3859f).epsilon(0.001));
    CHECK(out == 0.5f); // la somma, tagliata al limite
  }

  TEST_CASE("dt non valido: uscita 0") {
    Pid pid = makePid();
    CHECK(pid.update(100.0f, 0.0f, 0.0f, {1.0f, 1.0f, 1.0f}) == 0.0f);
  }
}
