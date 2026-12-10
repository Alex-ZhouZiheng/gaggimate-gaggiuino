#pragma once
#include <Arduino.h>

namespace coffee {
// Before firmware takes control (bench, 2026-12-09, multimeter on the MCU pins, USB power): with NRST held,
// PA15 0.4 mV and PA1 9.7 mV; in ROM DFU, PA15 ~0 and PA1 0..~25 mV wandering (floating). With NRST held, PC13
// sits at ~0.5 V and the Black Pill's C13 LED (on the 3V3 side of PC13) is lit, so something on the carrier sinks
// that current: too low for an opto LED fed straight from PC13, possibly a transistor input.
// UNVERIFIED: whether the valve SSR gets drive in reset/DFU, the cold power-up/brown-out transient (needs a scope)
// and the downstream driver outputs.
constexpr unsigned boilerBit = 15, gateBit = 1, valveBit = 13;
constexpr uint8_t boilerPin = PA15, gatePin = PA1, valvePin = PC13, zeroPin = PA0;
static_assert(boilerPin == 15 && valvePin == 31); // U585CI variant digitalPin[] indices
static_assert(PA_15 == boilerBit && PA_1 == gateBit && PC_13 == (2 << 4) + valveBit);
inline void boilerOff() { GPIOA->BSRR = 1u << (boilerBit + 16); }
} // namespace coffee
