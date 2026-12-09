#ifndef SUNTON8048DRIVER_H
#define SUNTON8048DRIVER_H

#include "Driver.h"
#include <display/drivers/Sunton8048/Sunton8048Panel.h>

// Wired CoffeeHat link on GPIO17/18 (Serial1); see sunton8048::PIN_UART_TX/RX.
// Off in env:display-sunton8048, on in env:display-sunton8048-coffeehat.
#ifndef SUNTON8048_CONTROLLER_UART
#define SUNTON8048_CONTROLLER_UART 0
#endif

class Sunton8048Driver : public Driver {
  public:
    bool isCompatible() override { return true; }
    void init() override;
    void setBrightness(int brightness) override { panel.setBrightness(brightness < 0 ? 0 : brightness); }
    // The TF slot is on SPI (CS 10), not the SD_MMC bus the other drivers use.
    bool supportsSDCard() override { return false; }
    bool installSDCard() override { return false; }
    bool supportsUART() override { return SUNTON8048_CONTROLLER_UART != 0; }
    UartConf getUARTConf() override { return {sunton8048::PIN_UART_TX, sunton8048::PIN_UART_RX}; }

    static Sunton8048Driver *getInstance() {
        if (instance == nullptr) {
            instance = new Sunton8048Driver();
        }
        return instance;
    }

  private:
    static Sunton8048Driver *instance;
    Sunton8048Panel panel;

    Sunton8048Driver() = default;
};

#endif // SUNTON8048DRIVER_H
