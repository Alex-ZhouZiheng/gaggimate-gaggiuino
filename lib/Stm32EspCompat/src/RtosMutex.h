// BasicLockable FreeRTOS mutex for code written against std::mutex (newlib on bare metal has no gthreads).
#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace gm {
class RtosMutex {
  public:
    RtosMutex() : _handle(xSemaphoreCreateMutex()) { configASSERT(_handle); }
    ~RtosMutex() { vSemaphoreDelete(_handle); }
    RtosMutex(const RtosMutex &) = delete;
    RtosMutex &operator=(const RtosMutex &) = delete;
    void lock() { xSemaphoreTake(_handle, portMAX_DELAY); }
    bool try_lock() { return xSemaphoreTake(_handle, 0) == pdTRUE; }
    void unlock() { xSemaphoreGive(_handle); }

  private:
    SemaphoreHandle_t _handle;
};
} // namespace gm
