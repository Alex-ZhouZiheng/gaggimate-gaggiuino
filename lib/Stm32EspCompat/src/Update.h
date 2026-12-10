// ESP32 Update API on the U585, used by UartOtaReceiver: the image goes into the inactive flash bank and is checked
// (MD5 over the programmed flash, vector table) before CoffeeHatOta.h swaps the banks.
#pragma once
#include <Arduino.h>

#define U_FLASH 0

class UpdateClass {
  public:
    enum Error : uint8_t {
        ERR_OK = 0,
        ERR_TOO_LARGE = 1,
        ERR_BUSY = 2,     // a swap is already armed
        ERR_FLASH = 3,    // unlock, erase or program failed
        ERR_SIZE = 4,     // end() before all bytes arrived, or more than announced
        ERR_MD5 = 5,      // programmed flash does not match the announced MD5
        ERR_IMAGE = 6,    // no plausible Cortex-M vector table
        ERR_SWAP = 7,     // option-byte programming failed
        ERR_NOT_RUNNING = 8,
    };
    bool begin(size_t size, int = U_FLASH);
    bool setMD5(const char *hex);
    size_t write(uint8_t *data, size_t length);
    bool end(bool = false);
    bool isRunning() const { return running; }
    void abort();
    uint8_t getError() const { return error; }
    const char *errorString() const;

  private:
    bool running = false;
    uint8_t error = ERR_OK;
    size_t size = 0, received = 0, programmed = 0;
    uint32_t erasedPages = 0;
    alignas(4) uint8_t pending[16]{};
    size_t pendingLen = 0;
    uint8_t expectedMd5[16]{};
    bool haveMd5 = false;

    bool fail(Error e);
    bool program(const uint8_t *quadword);
};
extern UpdateClass Update;
