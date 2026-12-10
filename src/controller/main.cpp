#include "main.h"
#include "ControllerConfig.h"
#include "GaggiMateController.h"

GaggiMateController controller(BUILD_GIT_VERSION);

#ifdef ARDUINO_ARCH_STM32
#include <CoffeeHatOta.h>
#include <CoffeeHatSafety.h>
#include <IWatchdog.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// On the ESP32 the Arduino loop already runs inside FreeRTOS. Here setup() is plain bare metal, so the controller gets
// its own task and the scheduler starts at the end of setup(); loop() is never reached.
static constexpr uint32_t CONTROLLER_TASK_STACK_BYTES = 8192;
static constexpr UBaseType_t CONTROLLER_TASK_PRIORITY = 1;
// The control loop runs every 250 ms; a stall of several cycles resets the MCU, and a reset leaves the outputs low.
static constexpr uint32_t WATCHDOG_TIMEOUT_US = 2000000;

static uint32_t bootResetFlags;
static coffee::ota::Boot otaBoot = coffee::ota::Boot::Normal;

#if GM_LOG_LEVEL >= 3
// Development build only. Repeated every 10 s because USB CDC drops whatever is written before a terminal opens the
// port. The reset flags are the ones this boot started with: IWDG=1 means the watchdog reset the board.
static void logBootState() {
    const uint32_t f = bootResetFlags;
    const uint32_t optr = FLASH->OPTR;
    ESP_LOGI("Bench", "reset IWDG=%d WWDG=%d SFT=%d BOR=%d PIN=%d OBL=%d LPWR=%d | faults=0x%x",
             !!(f & RCC_CSR_IWDGRSTF), !!(f & RCC_CSR_WWDGRSTF), !!(f & RCC_CSR_SFTRSTF), !!(f & RCC_CSR_BORRSTF),
             !!(f & RCC_CSR_PINRSTF), !!(f & RCC_CSR_OBLRSTF), !!(f & RCC_CSR_LPWRRSTF), coffee::faults);
    ESP_LOGI("Bench", "OPTR=0x%08lx RDP=0x%02lx PA15_PUPEN=%d nSWBOOT0=%d nBOOT0=%d TZEN=%d",
             static_cast<unsigned long>(optr), static_cast<unsigned long>(optr & FLASH_OPTR_RDP),
             !!(optr & FLASH_OPTR_PA15_PUPEN), !!(optr & FLASH_OPTR_nSWBOOT0), !!(optr & FLASH_OPTR_nBOOT0),
             !!(optr & FLASH_OPTR_TZEN));
}
#endif

static void controllerTask(void *) {
    if (coffee::faults & coffee::Options)
        ESP_LOGE("main", "PA15 option-byte verification failed; outputs inhibited");
    if (otaBoot == coffee::ota::Boot::Trial)
        ESP_LOGI("main", "Running updated firmware %s on trial", BUILD_GIT_VERSION);
    else if (otaBoot == coffee::ota::Boot::RolledBack)
        ESP_LOGE("main", "Updated firmware crashed on trial; rolled back to %s", BUILD_GIT_VERSION);
    controller.setup();
    coffee::finishBoot();
#if GM_LOG_LEVEL >= 3
    uint32_t lastBootLog = millis() - 10000;
#endif
    for (;;) {
        controller.loop();
        coffee::heartbeat(coffee::ControllerTask);
#ifdef GM_OTA_CRASH_TEST // test image for the update rollback: fault 15 s after boot
        if (millis() > 15000)
            *reinterpret_cast<volatile uint32_t *>(0xFFFFFFF0u) = 0;
#endif
#if GM_LOG_LEVEL >= 3
        if (millis() - lastBootLog >= 10000) {
            lastBootLog = millis();
            logBootState();
        }
#endif
    }
}

void setup() {
    gm_outputs_off();
    const uint32_t flags = RCC->CSR;
    bootResetFlags = flags;
    // On the U5, LSION lives in RCC->BDCR, which ignores writes until backup-domain access is enabled. The generic
    // U585 variant's SystemClock_Config never enables it, so IWatchdog.begin() would spin forever waiting for the LSI,
    // with the watchdog not yet running (seen on the bench: USB enumerated, nothing after). Open the backup domain
    // only for the LSI start, then close it again.
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();
    IWatchdog.begin(WATCHDOG_TIMEOUT_US);
    HAL_PWR_DisableBkUpAccess();
    // A firmware update swaps flash banks through an option-byte reload; this boot may be its trial run, or a crash
    // in the trial may send us back to the previous bank (no return then).
    otaBoot = coffee::ota::boot(flags);
    if (!coffee::configureOptions(flags))
        coffee::inhibit(coffee::Options);
    else
        __HAL_RCC_CLEAR_RESET_FLAGS();
    coffee::bootProgress();
    coffee::startLogging();
    xTaskCreate(coffee::supervise, "supervisor", 512, nullptr, 4, nullptr);
    xTaskCreatePinnedToCore(controllerTask, "controller", CONTROLLER_TASK_STACK_BYTES, nullptr, CONTROLLER_TASK_PRIORITY, nullptr,
                            1);
    vTaskStartScheduler();
    gm_fatal_reset();
}

void loop() {}
#else
void setup() {
    Serial.begin(115200);
    controller.setup();
}

void loop() { controller.loop(); }
#endif
