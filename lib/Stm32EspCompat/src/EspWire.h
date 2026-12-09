// ESP32 Wire API on STM32duino: begin(sda, scl, frequency) and a second bus object named Wire1.
#pragma once
#include <Wire.h>

class EspTwoWire : public TwoWire {
  public:
    using TwoWire::begin;
    bool begin(int sda, int scl, uint32_t frequency) {
        setSDA(static_cast<uint32_t>(sda));
        setSCL(static_cast<uint32_t>(scl));
        TwoWire::begin();
        setClock(frequency);
        return true;
    }
};
extern EspTwoWire Wire1;
