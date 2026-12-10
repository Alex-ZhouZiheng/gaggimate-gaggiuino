#include "GaggiuinoSafety.h"
#include "GaggiuinoOta.h"
#include <IWatchdog.h>
#if GM_LOG_LEVEL > 0
#include "GaggiuinoBenchDiag.h"
#include "GaggiuinoLog.h"
#endif

namespace coffee {
volatile unsigned faults = Boot;
volatile uint32_t generation[3]{};

static void outputLow(GPIO_TypeDef *gpio, unsigned bit) {
    const unsigned shift = 2 * bit;
    gpio->OTYPER &= ~(1u << bit);
    MODIFY_REG(gpio->MODER, 3u << shift, 1u << shift);
}
void gateOff() {
    GPIOA->BSRR = 1u << (gateBit + 16);
    outputLow(GPIOA, gateBit);
    if (__HAL_RCC_TIM2_IS_CLK_ENABLED()) {
        TIM2->DIER = 0;
        TIM2->CCER = 0;
        TIM2->CR1 = TIM_CR1_OPM;
        TIM2->CNT = 0;
        TIM2->SR = 0;
    }
}
// A transition to a failed/stale sensor stops even a running manual command once.
// A subsequent manual command may operate while pressure remains unavailable.
static bool pressureValid;
static uint32_t pressureAt;
void pressureSample(bool valid) {
    Guard lock;
    if (pressureValid && (!valid || millis() - pressureAt > 100)) {
        ++generation[Pump];
        gateOff();
    }
    pressureValid = valid;
    if (valid)
        pressureAt = millis();
}
void pollPressure() {
    Guard lock;
    if (pressureValid && millis() - pressureAt > 100)
        pressureSample(false);
}
bool pressureFresh() {
    Guard lock;
    return pressureValid && millis() - pressureAt <= 100;
}

void inhibit(Fault fault) {
    Guard lock;
    faults |= fault;
    for (auto &g : generation)
        ++g;
    gm_outputs_off();
}
void clear(Fault fault) {
    Guard lock;
    faults &= ~fault;
}

// The startup code zeros .bss only. Keep the whole expected OPTR across our reload.
// UNVERIFIED: SRAM retention across OBL reset on the assembled board. Missing evidence inhibits outputs.
struct OptionReceipt {
    uint32_t magic, expected, complement;
};
static volatile OptionReceipt receipt __attribute__((section(".noinit")));
constexpr uint32_t optionMagic = 0x43484f42;

bool configureOptions(uint32_t flags) {
    const uint32_t before = FLASH->OPTR;
    if ((flags & RCC_CSR_OBLRSTF) && !(before & FLASH_OPTR_PA15_PUPEN) && ota::expectedOptionReload(before))
        return true; // our own bank swap (GaggiuinoOta.h)
    if (flags & RCC_CSR_OBLRSTF) {
        if (receipt.magic != optionMagic || receipt.expected != before || receipt.complement != ~before ||
            (before & FLASH_OPTR_PA15_PUPEN))
            return false;
        receipt.magic = 0;
        return true;
    }
    if (receipt.magic == optionMagic)
        return false; // interrupted transaction
    if (!(before & FLASH_OPTR_PA15_PUPEN))
        return true;
    if (HAL_FLASH_Unlock() != HAL_OK)
        return false;
    receipt.expected = before & ~FLASH_OPTR_PA15_PUPEN;
    receipt.complement = ~receipt.expected;
    receipt.magic = optionMagic;
    __DSB();
    FLASH_OBProgramInitTypeDef ob{};
    ob.OptionType = OPTIONBYTE_USER;
    ob.USERType = OB_USER_PA15_PUPEN;
    ob.USERConfig = OB_PA15_PUP_DISABLE;
    if (HAL_FLASH_OB_Unlock() == HAL_OK && HAL_FLASHEx_OBProgram(&ob) == HAL_OK &&
        FLASH->OPTR == (before & ~FLASH_OPTR_PA15_PUPEN))
        HAL_FLASH_OB_Launch(); // successful reload resets the chip
    HAL_FLASH_OB_Lock();
    HAL_FLASH_Lock();
    return false;
}

static volatile uint32_t beat[5]{}, seen, progress;
static volatile unsigned expected = (1u << AdcTask) - 1;
static volatile bool bootFinished;
void expectAdcTask() {
    Guard lock;
    expected |= 1u << AdcTask;
}
void heartbeat(Task task) {
    Guard lock;
    beat[task] = millis();
    seen |= 1u << task;
}
void bootProgress() { progress = millis(); }
void finishBoot() {
    bootProgress();
    bootFinished = true;
}
void supervise(void *) {
    // UNVERIFIED: confirm these commissioning deadlines and IWDG LSI tolerance on the target.
    constexpr unsigned limits[] = {750, 100, 750, 100, 350};
    bool started = false;
    for (;;) {
        bool healthy = true;
        {
            Guard lock;
            pollPressure();
            uint32_t now = millis();
            if (!started)
                healthy = now - progress <= 1600;
            for (unsigned i = 0; i < sizeof(limits) / sizeof(limits[0]); ++i)
                if ((seen & (1u << i)) && now - beat[i] > limits[i])
                    healthy = false;
            // A missing or failed thermocouple is not a stall: Max31855Thermocouple reports it through
            // thermalRunawayShutdown() and Heater refuses to heat on stale data. Only the task's heartbeat counts here.
            if (healthy && bootFinished && seen == expected && !started) {
                clear(Boot);
                started = true;
            }
#if GM_LOG_LEVEL > 0
            volatile auto &diag = bench::diag();
            diag.tick = now;
            diag.seen = seen;
            diag.bootFinished = bootFinished | (started << 1) | (healthy << 2);
            diag.faults = faults;
            for (unsigned i = 0; i < 5; ++i)
                diag.beat[i] = beat[i];
            log::snapshotUsb();
#endif
        }
        if (!healthy) {
            inhibit(Stalled);
            for (;;)
                vTaskSuspend(nullptr); // only this task feeds the watchdog
        } else
            IWatchdog.reload();
        vTaskDelay(pdMS_TO_TICKS(25));
    }
}
} // namespace coffee

extern "C" void gm_outputs_off() {
    coffee::Guard lock;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    GPIOA->BSRR = ((1u << coffee::boilerBit) | (1u << coffee::gateBit)) << 16;
    GPIOC->BSRR = 1u << (16 + coffee::valveBit);
    coffee::outputLow(GPIOA, coffee::boilerBit);
    coffee::outputLow(GPIOC, coffee::valveBit);
    coffee::gateOff();
    __DSB();
}
extern "C" void gm_fatal_reset() {
    __disable_irq();
    gm_outputs_off();
    NVIC_SystemReset();
    __builtin_unreachable();
}
#ifndef NDEBUG
extern "C" void _Error_Handler(const char *, int) { gm_fatal_reset(); }

#endif

// Hardware faults may arrive with an unusable task or interrupt stack.
extern "C" {
alignas(8) __attribute__((used)) uint32_t faultStack[128];
__attribute__((naked)) void __wrap_HardFault_Handler() {
    asm volatile("cpsid i\nldr r0, =faultStack+512\nmovs r1, #0\nmsr msplim, r1\nmsr msp, r0\nb gm_fatal_reset");
}
#define FAULT(name) void __wrap_##name() __attribute__((alias("__wrap_HardFault_Handler")))
FAULT(BusFault_Handler);
FAULT(UsageFault_Handler);
FAULT(MemManage_Handler);
FAULT(NMI_Handler);
}
