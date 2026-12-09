#include "DigitalInput.h"

DigitalInput::DigitalInput(uint8_t pin, const input_callback_t &callback, const int debounce_count,
                           const int release_debounce_count)
    : _pin(pin), _debounce_count(debounce_count),
      _release_debounce_count(release_debounce_count > 0 ? release_debounce_count : debounce_count), _callback(callback) {}

void DigitalInput::setup() {
    pinMode(_pin, INPUT_PULLUP);
    xTaskCreate(loopTask, "DigitalInput::loop", configMINIMAL_STACK_SIZE * 4, this, 1, &taskHandle);
}

void DigitalInput::loop() {
    if (const int state = digitalRead(_pin); state != _last_state) {
        _stable_counter = 1;
        _last_state = state;
        ESP_LOGI("DigitalInput", "Volatile state changed: %d, counter: %d", !_last_state, _stable_counter);
    } else {
        _stable_counter++;
    }
#ifdef ARDUINO_ARCH_STM32
    constexpr uint8_t threshold = 2;
#else
    const auto threshold = _last_state == LOW ? _debounce_count : _release_debounce_count;
#endif
    if (_stable_counter >= threshold && _current_state != _last_state) {
        _current_state = _last_state;
#ifdef ARDUINO_ARCH_STM32
        if (_current_state == HIGH)
            _releasedSinceBoot = true;
        if (_releasedSinceBoot)
            _callback(!_current_state);
#else
        _callback(!_current_state);
#endif
        ESP_LOGI("DigitalInput", "Stable State changed: %d, counter: %d", !_current_state, _stable_counter);
    }
    _stable_counter = min(_stable_counter, threshold);
}

void DigitalInput::loopTask(void *arg) {
    auto *input = static_cast<DigitalInput *>(arg);
    while (true) {
        input->loop();
        vTaskDelay(INPUT_CHECK_INTERVAL_MS / portTICK_PERIOD_MS);
    }
}
