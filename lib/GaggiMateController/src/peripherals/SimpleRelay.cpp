#include "SimpleRelay.h"
#ifdef ARDUINO_ARCH_STM32
#include <CoffeeHatSafety.h>
#endif

SimpleRelay::SimpleRelay(int pin, uint8_t onState) : state(false) {
    this->_pin = pin;
    this->_onState = onState;
}

// 0xFF = no output on this board: the relay still tracks its state but never touches a pin.
static constexpr int NO_PIN = 0xFF;

void SimpleRelay::setup() {
#ifdef ARDUINO_ARCH_STM32
    if (_pin == coffee::valvePin) {
        set(false); // early-off already configured PC13 as a push-pull output
        return;
    }
#endif
    if (_pin == NO_PIN)
        return;
    pinMode(_pin, OUTPUT);
    digitalWrite(_pin, !_onState);
}

void SimpleRelay::set(bool state) {
#ifdef ARDUINO_ARCH_STM32
    if (_pin == coffee::valvePin) {
        coffee::Guard lock;
        ++coffee::generation[coffee::Valve];
        this->state = state && !coffee::faults;
        GPIOC->BSRR = 1u << (coffee::valveBit + (this->state ? 0 : 16));
        return;
    }
#endif
    this->state = state;
    if (_pin == NO_PIN)
        return;
    digitalWrite(_pin, state ? _onState : !_onState);
    ESP_LOGV(LOG_TAG, "Switching to: %u", state);
}
