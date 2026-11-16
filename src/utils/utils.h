#pragma once
#include <cstdint>

// Valori CRSF della radio a -100% e +100%.
constexpr uint16_t RC_MIN = 172;
constexpr uint16_t RC_MAX = 1811;
constexpr uint16_t RC_CENTER = 992;

// Primo tratto dello stick del gas che vale ancora "gas a zero".
constexpr uint16_t THROTTLE_DEADBAND = 20;

// Come map() di Arduino ma con i float: map() lavora con i long e
// troncherebbe 0.0..1.0 a 0 o 1.
float mapRange(float value, float inMin, float inMax, float outMin,
               float outMax);
