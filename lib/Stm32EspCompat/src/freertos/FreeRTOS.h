// ESP-IDF style <freertos/...> include paths on top of STM32FreeRTOS, plus the few ESP-only extensions in use.
#pragma once
#include <STM32FreeRTOS.h>
#include <task.h>
#include "../gm_esp_compat.h"

// FreeRTOS 10.4 renamed vTaskDelayUntil and made it report whether it slept; STM32FreeRTOS ships 10.3.
#if (tskKERNEL_VERSION_MAJOR < 10) || (tskKERNEL_VERSION_MAJOR == 10 && tskKERNEL_VERSION_MINOR < 4)
// Its return value is unreliable across preemption. Callers must ignore it.
static inline BaseType_t xTaskDelayUntil(TickType_t *const previousWakeTime, const TickType_t timeIncrement) {
    const TickType_t before = xTaskGetTickCount();
    vTaskDelayUntil(previousWakeTime, timeIncrement);
    return xTaskGetTickCount() != before ? pdTRUE : pdFALSE;
}
#endif

// Single core: the core affinity argument is dropped.
#define xTaskCreatePinnedToCore(fn, name, stackBytes, arg, prio, handle, core)                                                  \
    xTaskCreate((fn), (name), gm_stack_words(stackBytes), (arg), (prio), (handle))

// ESP-IDF sizes stacks in bytes, vanilla FreeRTOS in words.
static inline configSTACK_DEPTH_TYPE gm_stack_words(uint32_t bytes) {
    return (configSTACK_DEPTH_TYPE)((bytes + sizeof(StackType_t) - 1) / sizeof(StackType_t));
}

// ESP-IDF spinlocks; on one core a critical section is enough. Variadic so FreeRTOS's own
// taskENTER_CRITICAL() -> portENTER_CRITICAL() expansions keep working.
typedef struct {
    int unused;
} portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {0}
#undef portENTER_CRITICAL
#undef portEXIT_CRITICAL
#define portENTER_CRITICAL(...) vPortEnterCritical()
#define portEXIT_CRITICAL(...) vPortExitCritical()
#define portENTER_CRITICAL_ISR(mux) UBaseType_t gm_isr_saved_mask = taskENTER_CRITICAL_FROM_ISR()
#define portEXIT_CRITICAL_ISR(mux) taskEXIT_CRITICAL_FROM_ISR(gm_isr_saved_mask)
