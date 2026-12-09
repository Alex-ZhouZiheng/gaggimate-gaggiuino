#pragma once
#include "CoffeeHatPins.h"

namespace coffee {
// Single-core exclusion also covers the priority-4 zero-cross ISR.
struct Guard {
    uint32_t saved = __get_PRIMASK();
    Guard() { __disable_irq(); }
    ~Guard() { __set_PRIMASK(saved); }
    Guard(const Guard &) = delete;
};
enum Fault : unsigned { Boot = 1, Timeout = 2, Thermal = 4, Options = 8, Stalled = 16, Update = 32 };
enum Actuator { Pump, Boiler, Valve };
enum Task { ControllerTask, HeaterTask, ThermalTask, PumpTask, AdcTask };
extern volatile unsigned faults;
extern volatile uint32_t generation[3];
void inhibit(Fault fault);
void clear(Fault fault);
void gateOff();
void pressureSample(bool valid);
bool pressureFresh();
void pollPressure();
bool configureOptions(uint32_t resetFlags);
void expectAdcTask();
void heartbeat(Task task);
void bootProgress();
void finishBoot();
void supervise(void *);
void startLogging();
} // namespace coffee
extern "C" void gm_outputs_off();
extern "C" void gm_fatal_reset();
