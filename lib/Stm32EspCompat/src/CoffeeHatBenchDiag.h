#pragma once
#include <cstdint>

// Development build only (GM_LOG_LEVEL > 0). A RAM snapshot at a fixed address near the top of SRAM: the startup
// code does not clear it, and it lies outside the first 32 KB that the ROM DFU bootloader refuses to read. After
// BOOT0 + NRST it can be read without USB logging:
//     STM32_Programmer_CLI -c port=usb1 -u 0x200BF000 0x200 diag.bin
// The main stack (0x200C0000 downwards, used before the scheduler and by interrupts) stays well above it.
namespace coffee::bench {
constexpr uint32_t Address = 0x200BF000;
constexpr uint32_t Magic = 0x434E4542; // "BENC"
struct Diag {
    uint32_t magic, boots;
    // Supervisor snapshot, every 25 ms.
    uint32_t tick, seen, bootFinished, faults, beat[5];
    // Log pipeline counters.
    uint32_t produced, enqueueFailed, dequeued, notConnected, noRoom, sent;
    // USB CDC state, from the supervisor snapshot.
    uint32_t devState, dtr, txState, connected;
    char lastLine[160];
};
inline volatile Diag &diag() { return *reinterpret_cast<volatile Diag *>(Address); }
} // namespace coffee::bench
