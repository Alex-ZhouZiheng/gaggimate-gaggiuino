#include "main.h"
#include "ControllerConfig.h"
#include "GaggiMateController.h"

GaggiMateController controller(BUILD_GIT_VERSION);

#ifdef ARDUINO_ARCH_STM32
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

static void controllerTask(void *) {
    if (coffee::faults & coffee::Options)
        ESP_LOGE("main", "PA15 option-byte verification failed; outputs inhibited");
    controller.setup();
    coffee::finishBoot();
    for (;;) {
        controller.loop();
        coffee::heartbeat(coffee::ControllerTask);
    }
}

void setup() {
    gm_outputs_off();
    const uint32_t flags = RCC->CSR;
    IWatchdog.begin(WATCHDOG_TIMEOUT_US);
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
