#include "GaggiuinoOta.h"
#include "GaggiuinoSafety.h"
#include "Update.h"
#include <Arduino.h>
#include <cstring>
#include <esp_log.h>

namespace {
constexpr const char *TAG = "OTA";

// --------------------------------------------------------------------------------------------------------- MD5
// RFC 1321, small and slow enough for one pass over a ~200 KB image.
struct Md5 {
    uint32_t a = 0x67452301, b = 0xefcdab89, c = 0x98badcfe, d = 0x10325476;
    uint8_t block[64]{};
    size_t blockLen = 0;
    uint64_t total = 0;

    static uint32_t rol(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
    void transform(const uint8_t *p) {
        static const uint32_t K[64] = {
            0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
            0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
            0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
            0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
            0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
            0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
            0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
            0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
        static const uint8_t R[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                      5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                                      4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                      6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
        uint32_t m[16];
        for (int i = 0; i < 16; i++)
            m[i] = uint32_t(p[i * 4]) | uint32_t(p[i * 4 + 1]) << 8 | uint32_t(p[i * 4 + 2]) << 16 |
                   uint32_t(p[i * 4 + 3]) << 24;
        uint32_t A = a, B = b, C = c, D = d;
        for (int i = 0; i < 64; i++) {
            uint32_t f;
            int g;
            if (i < 16) {
                f = (B & C) | (~B & D);
                g = i;
            } else if (i < 32) {
                f = (D & B) | (~D & C);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                f = B ^ C ^ D;
                g = (3 * i + 5) % 16;
            } else {
                f = C ^ (B | ~D);
                g = (7 * i) % 16;
            }
            const uint32_t t = D;
            D = C;
            C = B;
            B = B + rol(A + f + K[i] + m[g], R[i]);
            A = t;
        }
        a += A;
        b += B;
        c += C;
        d += D;
    }
    void update(const uint8_t *p, size_t n) {
        total += n;
        while (n--) {
            block[blockLen++] = *p++;
            if (blockLen == 64) {
                transform(block);
                blockLen = 0;
            }
        }
    }
    void finish(uint8_t out[16]) {
        const uint64_t bits = total * 8;
        const uint8_t pad = 0x80, zero = 0;
        update(&pad, 1);
        while (blockLen != 56)
            update(&zero, 1);
        uint8_t len[8];
        for (int i = 0; i < 8; i++)
            len[i] = uint8_t(bits >> (8 * i));
        update(len, 8);
        const uint32_t s[4] = {a, b, c, d};
        for (int i = 0; i < 16; i++)
            out[i] = uint8_t(s[i / 4] >> (8 * (i % 4)));
    }
};

// ------------------------------------------------------------------------------------------- flash geometry
// The inactive bank always sits in the upper half of the address space; erase takes the physical bank number.
uint32_t inactiveBase() { return FLASH_BASE + FLASH_BANK_SIZE; } // FLASH_BANK_SIZE reads the flash-size register
uint32_t inactivePhysicalBank() { return (FLASH->OPTR & FLASH_OPTR_SWAP_BANK) ? FLASH_BANK_1 : FLASH_BANK_2; }

void invalidateICache() {
    if (ICACHE->CR & ICACHE_CR_EN) {
        ICACHE->CR |= ICACHE_CR_CACHEINV;
        while (ICACHE->SR & ICACHE_SR_BUSYF) {
        }
    }
}

// ------------------------------------------------------------------------------------------- backup registers
constexpr uint32_t MAGIC = 0x4f544131; // "OTA1"
enum State : uint32_t { Swapping = 1, Trial = 2, RollingBack = 3, RolledBack = 4 };
volatile uint32_t &bkpMagic() { return TAMP->BKP0R; }
volatile uint32_t &bkpState() { return TAMP->BKP1R; }
volatile uint32_t &bkpExpected() { return TAMP->BKP2R; }
volatile uint32_t &bkpComplement() { return TAMP->BKP3R; }

// Backup registers ignore writes unless PWR DBP is set. Reads only need the RTC APB clock.
struct BackupAccess {
    BackupAccess() {
        __HAL_RCC_PWR_CLK_ENABLE();
        __HAL_RCC_RTCAPB_CLK_ENABLE();
        HAL_PWR_EnableBkUpAccess();
    }
    ~BackupAccess() { HAL_PWR_DisableBkUpAccess(); }
};

void record(State state, uint32_t expected) {
    BackupAccess access;
    bkpExpected() = expected;
    bkpComplement() = ~expected;
    bkpState() = state;
    bkpMagic() = MAGIC;
    __DSB();
}

bool recorded(State state) { return bkpMagic() == MAGIC && bkpState() == state; }

// Toggle SWAP_BANK in the option bytes; the new mapping applies after the next option-byte load.
bool programSwap(State state) {
    const uint32_t expected = FLASH->OPTR ^ FLASH_OPTR_SWAP_BANK;
    record(state, expected);
    FLASH_OBProgramInitTypeDef ob{};
    ob.OptionType = OPTIONBYTE_USER;
    ob.USERType = OB_USER_SWAP_BANK;
    ob.USERConfig = (expected & FLASH_OPTR_SWAP_BANK) ? OB_SWAP_BANK_ENABLE : OB_SWAP_BANK_DISABLE;
    const bool ok = HAL_FLASH_Unlock() == HAL_OK && HAL_FLASH_OB_Unlock() == HAL_OK &&
                    HAL_FLASHEx_OBProgram(&ob) == HAL_OK && FLASH->OPTR == expected;
    if (!ok) {
        BackupAccess access;
        bkpMagic() = 0;
        HAL_FLASH_OB_Lock();
        HAL_FLASH_Lock();
    }
    return ok;
}

volatile bool armed;
} // namespace

// ------------------------------------------------------------------------------------------------ coffee::ota
namespace coffee::ota {
Boot boot(uint32_t flags) {
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_RCC_RTCAPB_CLK_ENABLE();
    if (bkpMagic() != MAGIC)
        return Boot::Normal;
    const bool reload = flags & RCC_CSR_OBLRSTF;
    const bool ours = FLASH->OPTR == bkpExpected() && bkpComplement() == ~bkpExpected();
    const bool crashed = flags & (RCC_CSR_IWDGRSTF | RCC_CSR_WWDGRSTF | RCC_CSR_SFTRSTF);
    switch (bkpState()) {
    case Swapping:
        if (reload && ours) {
            record(Trial, FLASH->OPTR);
            return Boot::Trial;
        }
        if (ours)
            launch(); // reset between programming and reload: finish the swap
        break;
    case Trial:
        if (!crashed)
            return Boot::Trial; // pin reset or brown-out: keep trying the new image
        if (programSwap(RollingBack))
            launch();
        break;
    case RollingBack:
        if (reload && ours) {
            record(RolledBack, FLASH->OPTR);
            return Boot::RolledBack;
        }
        if (ours)
            launch();
        break;
    case RolledBack:
        return Boot::RolledBack;
    }
    BackupAccess access; // inconsistent record: forget it, the active bank stays
    bkpMagic() = 0;
    return Boot::Normal;
}

bool expectedOptionReload(uint32_t optr) {
    return (recorded(Trial) || recorded(RolledBack)) && bkpExpected() == optr && bkpComplement() == ~optr;
}

bool trialPending() { return recorded(Trial); }

void confirm() {
    if (!trialPending())
        return;
    BackupAccess access;
    bkpMagic() = 0;
    ESP_LOGI(TAG, "New firmware confirmed");
}

bool armSwap() {
    if (armed)
        return true;
    armed = programSwap(Swapping);
    return armed;
}

bool launchPending() { return armed; }

void launch() {
    __disable_irq();
    gm_outputs_off();
    HAL_FLASH_Unlock();
    HAL_FLASH_OB_Unlock();
    HAL_FLASH_OB_Launch(); // resets the chip
    NVIC_SystemReset();
    __builtin_unreachable();
}
} // namespace coffee::ota

// ------------------------------------------------------------------------------------------------ UpdateClass
bool UpdateClass::fail(Error e) {
    error = e;
    if (running) {
        HAL_FLASH_Lock();
        running = false;
    }
    return false;
}

bool UpdateClass::begin(size_t imageSize, int) {
    if (running)
        abort();
    error = ERR_OK;
    if (coffee::ota::launchPending())
        return fail(ERR_BUSY);
    if (imageSize == 0 || imageSize > FLASH_BANK_SIZE)
        return fail(ERR_TOO_LARGE);
    if (HAL_FLASH_Unlock() != HAL_OK)
        return fail(ERR_FLASH);
    running = true;
    size = imageSize;
    received = programmed = pendingLen = 0;
    erasedPages = 0;
    haveMd5 = false;
    ESP_LOGI(TAG, "Writing %u bytes to the inactive bank", static_cast<unsigned>(imageSize));
    return true;
}

bool UpdateClass::setMD5(const char *hex) {
    if (hex == nullptr || strlen(hex) != 32)
        return false;
    for (int i = 0; i < 16; i++) {
        unsigned v;
        if (sscanf(hex + 2 * i, "%2x", &v) != 1)
            return false;
        expectedMd5[i] = static_cast<uint8_t>(v);
    }
    haveMd5 = true;
    return true;
}

bool UpdateClass::program(const uint8_t *quadword) {
    const uint32_t offset = programmed;
    const uint32_t page = offset / FLASH_PAGE_SIZE;
    while (erasedPages <= page) {
        FLASH_EraseInitTypeDef erase{};
        erase.TypeErase = FLASH_TYPEERASE_PAGES;
        erase.Banks = inactivePhysicalBank();
        erase.Page = erasedPages;
        erase.NbPages = 1;
        uint32_t badPage = 0;
        if (HAL_FLASHEx_Erase(&erase, &badPage) != HAL_OK)
            return fail(ERR_FLASH);
        ++erasedPages;
    }
    alignas(4) uint32_t words[4];
    std::memcpy(words, quadword, sizeof(words));
    if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_QUADWORD, inactiveBase() + offset, reinterpret_cast<uint32_t>(words)) != HAL_OK)
        return fail(ERR_FLASH);
    programmed += 16;
    return true;
}

size_t UpdateClass::write(uint8_t *data, size_t length) {
    if (!running) {
        error = ERR_NOT_RUNNING;
        return 0;
    }
    if (received + length > size) {
        fail(ERR_SIZE);
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        pending[pendingLen++] = data[i];
        if (pendingLen == sizeof(pending)) {
            if (!program(pending))
                return 0;
            pendingLen = 0;
        }
    }
    received += length;
    return length;
}

bool UpdateClass::end(bool) {
    if (!running)
        return fail(ERR_NOT_RUNNING);
    if (received != size)
        return fail(ERR_SIZE);
    if (pendingLen) {
        std::memset(pending + pendingLen, 0xFF, sizeof(pending) - pendingLen);
        if (!program(pending))
            return false;
        pendingLen = 0;
    }
    HAL_FLASH_Lock();
    invalidateICache();

    // Check what the flash holds, not what we were sent.
    const auto *image = reinterpret_cast<const uint8_t *>(inactiveBase());
    Md5 md5;
    md5.update(image, size);
    uint8_t digest[16];
    md5.finish(digest);
    if (haveMd5 && std::memcmp(digest, expectedMd5, sizeof(digest)) != 0) {
        running = false;
        return fail(ERR_MD5);
    }
    const auto *vectors = reinterpret_cast<const uint32_t *>(inactiveBase());
    const uint32_t sp = vectors[0], reset = vectors[1];
    const bool plausible = sp >= SRAM1_BASE && sp <= SRAM1_BASE + 0xC0000 && (sp & 7) == 0 && (reset & 1) &&
                           reset >= FLASH_BASE && reset < FLASH_BASE + size;
    running = false;
    if (!plausible)
        return fail(ERR_IMAGE);
    if (!coffee::ota::armSwap())
        return fail(ERR_SWAP);
    ESP_LOGI(TAG, "Image verified; banks swap on restart");
    return true;
}

void UpdateClass::abort() {
    if (running)
        HAL_FLASH_Lock();
    running = false;
    pendingLen = 0;
}

const char *UpdateClass::errorString() const {
    switch (error) {
    case ERR_OK: return "ok";
    case ERR_TOO_LARGE: return "image larger than a flash bank";
    case ERR_BUSY: return "a bank swap is already armed";
    case ERR_FLASH: return "flash erase or program failed";
    case ERR_SIZE: return "image size mismatch";
    case ERR_MD5: return "MD5 mismatch";
    case ERR_IMAGE: return "no valid vector table";
    case ERR_SWAP: return "option-byte programming failed";
    case ERR_NOT_RUNNING: return "no update running";
    }
    return "unknown";
}
