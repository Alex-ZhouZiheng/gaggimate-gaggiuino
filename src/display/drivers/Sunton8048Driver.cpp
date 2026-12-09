#include "Sunton8048Driver.h"
#include <display/drivers/common/LV_Helper.h>

Sunton8048Driver *Sunton8048Driver::instance = nullptr;

void Sunton8048Driver::init() {
    printf("Sunton8048Driver initializing\n");
    if (!panel.begin()) {
        for (uint8_t i = 0; i < 20; i++) {
            Serial.println(F("Error, failed to initialize Sunton 8048S043C panel"));
            delay(1000);
        }
        ESP.restart();
    }
    beginLvglHelper(panel);
}
