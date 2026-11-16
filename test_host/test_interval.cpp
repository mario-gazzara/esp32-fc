// Test doctest della libreria interval, pensati per girare e debuggare in
// locale: `make -C test_host test` oppure la config VS Code
// "Debug host tests interval (doctest)". Stessi casi dei test Unity in
// test/test_interval.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdint>

#include "interval.h"

TEST_SUITE("Interval") {
  TEST_CASE("il primo controllo dopo l'avvio scatta subito") {
    Interval t(1000);
    CHECK(t.isReady(1500000));
  }

  TEST_CASE("non scatta prima della fine del periodo") {
    Interval t(1000);
    CHECK(t.isReady(5000));
    CHECK_FALSE(t.isReady(5001));
    CHECK_FALSE(t.isReady(5999));
    CHECK(t.isReady(6000));
  }

  TEST_CASE("scatta una volta per periodo") {
    Interval t(1000);
    int count = 0;
    for (uint32_t now = 5000; now < 10000; now++) {
      if (t.isReady(now))
        count++;
    }
    CHECK(count == 5);
  }

  TEST_CASE("un piccolo ritardo non si accumula") {
    Interval t(1000);
    CHECK(t.isReady(5000));
    CHECK(t.isReady(6030));
    CHECK(t.isReady(7000));
  }

  TEST_CASE("molto indietro: riparte da adesso invece di recuperare") {
    Interval t(1000);
    CHECK(t.isReady(5000));
    CHECK(t.isReady(55000));
    CHECK_FALSE(t.isReady(55000));
    CHECK_FALSE(t.isReady(55999));
    CHECK(t.isReady(56000));
  }

  TEST_CASE("funziona quando micros() ricomincia da 0") {
    Interval t(1000);
    uint32_t start = UINT32_MAX - 999;
    CHECK(t.isReady(start));
    CHECK_FALSE(t.isReady(UINT32_MAX));
    CHECK(t.isReady(0));
    CHECK_FALSE(t.isReady(999));
    CHECK(t.isReady(1000));
  }
}
