#pragma once

// Sunton ESP32-8048S043C: 4.3" 800x480 RGB565 panel (ST7262-class, no SPI init
// sequence needed), GT911 capacitive touch on I2C, backlight PWM on GPIO2.
// Used as the Gaggiuino Gen3 screen; wired to the Gaggiuino J1 UART on GPIO17/18.

#include <Arduino.h>

#ifndef BOARD_HAS_PSRAM
#error "Please turn on PSRAM to OPI !"
#endif

#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>

#include <display/drivers/common/Display.h>
#include <display/drivers/common/ext.h>

// Pixel clock. Without IDF 5 bounce buffers a lower clock is the main lever
// against PSRAM-starvation drift while WiFi is busy; raise toward 16 MHz if stable.
#ifndef SUNTON8048_PCLK_HZ
#define SUNTON8048_PCLK_HZ (14 * 1000 * 1000)
#endif

// Log touch coordinates (raw GT911 and scaled) at most every 200 ms while pressed.
#ifndef SUNTON8048_TOUCH_DEBUG
#define SUNTON8048_TOUCH_DEBUG 0
#endif

namespace sunton8048 {
constexpr uint16_t WIDTH = 800;
constexpr uint16_t HEIGHT = 480;

constexpr int PIN_DE = 40;
constexpr int PIN_VSYNC = 41;
constexpr int PIN_HSYNC = 39;
constexpr int PIN_PCLK = 42;
// esp_lcd RGB565 bus order: DATA0..4 = B0..B4, DATA5..10 = G0..G5, DATA11..15 = R0..R4
constexpr int PIN_DATA[16] = {8, 3, 46, 9, 1, 5, 6, 7, 15, 16, 4, 45, 48, 47, 21, 14};

constexpr int PIN_BACKLIGHT = 2;

// GT911 shares the USB D-/D+ pads; USB-CDC must stay off on this board.
constexpr int PIN_TOUCH_SDA = 19;
constexpr int PIN_TOUCH_SCL = 20;
constexpr int PIN_TOUCH_RST = 38;
constexpr int PIN_TOUCH_INT = -1; // not routed on this board; touch is polled

// Wired controller link (Gaggiuino J1) on the board's "UART1" 4-pin connector (IO17 IO18 IO19 IO20), per the
// official Gaggiuino PCB v3 wiring diagram: J1 RX <- IO17, J1 TX -> IO18. The 1.25 mm UART0 connector carries
// only 5 V and GND to the controller, so UART0 and the CH340C stay free for the serial log.
constexpr uint8_t PIN_UART_TX = 17;
constexpr uint8_t PIN_UART_RX = 18;
} // namespace sunton8048

class Sunton8048Panel : public Display {
  public:
    Sunton8048Panel() = default;
    ~Sunton8048Panel() override;

    bool begin();
    // 0..16, the range GaggiMate's brightness settings use.
    void setBrightness(uint8_t level);
    uint8_t getBrightness() const { return _brightness; }

    uint16_t width() override { return sunton8048::WIDTH; }
    uint16_t height() override { return sunton8048::HEIGHT; }
    uint8_t getPoint(int16_t *x_array, int16_t *y_array, uint8_t get_point = 1) override;
    void pushColors(uint16_t x, uint16_t y, uint16_t x_end, uint16_t y_end, uint16_t *data) override;
    bool supportsDirectMode() override { return false; }

  private:
    bool initPanel();
    bool initTouch();

    esp_lcd_panel_handle_t _panelDrv = nullptr;
    TouchDrvGT911 *_touchDrv = nullptr;
    // Resolution the GT911's stored config reports; points are scaled from it
    // to the panel. Seen as 480x272 on a real 8048S043C.
    int16_t _touchResX = sunton8048::WIDTH;
    int16_t _touchResY = sunton8048::HEIGHT;
    uint8_t _brightness = 0;
};
