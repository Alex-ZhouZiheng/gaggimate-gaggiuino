#include "main.h"

#ifndef GAGGIMATE_HEADLESS
#include <lvgl.h>
#endif

Controller controller;

void setup() {
#if !SUNTON8048_CONTROLLER_UART // otherwise UART0's pads carry the controller link
    Serial.begin(115200);
#endif
    controller.setup();
}

void loop() {
    controller.loop();
    delay(50);
}
