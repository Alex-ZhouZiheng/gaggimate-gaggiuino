// The controller cannot be updated over the display UART yet: begin() refuses, so the display's
// UartOtaSender gets STATUS_BEGIN_FAILED and the running image stays untouched.
// TODO(WP3): dual-bank flash update (U585 has 2 x 1 MiB banks + SWAP_BANK).
#pragma once
#include <Arduino.h>

#define U_FLASH 0
#define UPDATE_ERROR_UNSUPPORTED 99

class UpdateClass {
  public:
    bool begin(size_t, int = U_FLASH) { return false; }
    bool setMD5(const char *) { return false; }
    size_t write(uint8_t *, size_t) { return 0; }
    bool end(bool = false) { return false; }
    bool isRunning() const { return false; }
    void abort() {}
    uint8_t getError() const { return UPDATE_ERROR_UNSUPPORTED; }
    const char *errorString() const { return "firmware update over UART is not supported on STM32 yet"; }
};
extern UpdateClass Update;
