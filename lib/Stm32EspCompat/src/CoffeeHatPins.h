#pragma once
#include <Arduino.h>

namespace coffee {
// UNVERIFIED: PA15/PA1/PC13 driver-side bias and isolation before firmware takes control.
constexpr unsigned boilerBit = 15, gateBit = 1, valveBit = 13;
constexpr uint8_t boilerPin = PA15, gatePin = PA1, valvePin = PC13, zeroPin = PA0;
static_assert(boilerPin == 15 && valvePin == 31); // U585CI variant digitalPin[] indices
static_assert(PA_15 == boilerBit && PA_1 == gateBit && PC_13 == (2 << 4) + valveBit);
inline void boilerOff() { GPIOA->BSRR = 1u << (boilerBit + 16); }
} // namespace coffee
