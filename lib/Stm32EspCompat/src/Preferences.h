// Placeholder for the ESP32 NVS-backed Preferences: nothing persists yet, begin() fails so callers fall back to
// defaults. Only the dual-boiler machine-hardware record uses it, which the Gaggiuino board (single boiler) never stores.
// TODO(WP3): back this with a flash page (U585: 8 KiB pages, 128-bit program granularity) if persistence is needed.
#pragma once
#include <Arduino.h>

class Preferences {
  public:
    bool begin(const char *, bool = false) { return false; }
    void end() {}
    size_t getBytesLength(const char *) { return 0; }
    size_t getBytes(const char *, void *, size_t) { return 0; }
    size_t putBytes(const char *, const void *, size_t) { return 0; }
};
