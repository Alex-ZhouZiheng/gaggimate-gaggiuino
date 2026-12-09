#include "Sunton8048Panel.h"

#include <Wire.h>
#include <esp_log.h>

static constexpr const char *LOG_TAG = "Sunton8048";

static constexpr uint8_t BL_PWM_CHANNEL = 0;
static constexpr uint32_t BL_PWM_FREQ = 20000;
static constexpr uint8_t BL_PWM_RESOLUTION = 8;
static constexpr uint8_t BRIGHTNESS_MAX = 16;

Sunton8048Panel::~Sunton8048Panel() {
    if (_panelDrv) {
        esp_lcd_panel_del(_panelDrv);
        _panelDrv = nullptr;
    }
    delete _touchDrv;
    _touchDrv = nullptr;
}

bool Sunton8048Panel::begin() {
    if (_panelDrv)
        return true;

    // Keep the backlight dark until the first frame is pushed by LVGL.
    ledcSetup(BL_PWM_CHANNEL, BL_PWM_FREQ, BL_PWM_RESOLUTION);
    ledcAttachPin(sunton8048::PIN_BACKLIGHT, BL_PWM_CHANNEL);
    ledcWrite(BL_PWM_CHANNEL, 0);

    if (!initPanel())
        return false;

    // A missing touch controller should not leave the screen black; the UI and
    // the web interface are still usable, so only log it.
    if (!initTouch())
        ESP_LOGE(LOG_TAG, "GT911 not found on SDA=%d SCL=%d", sunton8048::PIN_TOUCH_SDA, sunton8048::PIN_TOUCH_SCL);

    return true;
}

bool Sunton8048Panel::initPanel() {
    esp_lcd_rgb_panel_config_t panel_config = {
        .clk_src = LCD_CLK_SRC_PLL160M,
        .timings =
            {
                .pclk_hz = SUNTON8048_PCLK_HZ,
                .h_res = sunton8048::WIDTH,
                .v_res = sunton8048::HEIGHT,
                .hsync_pulse_width = 4,
                .hsync_back_porch = 8,
                .hsync_front_porch = 8,
                .vsync_pulse_width = 4,
                .vsync_back_porch = 8,
                .vsync_front_porch = 8,
                .flags =
                    {
                        .pclk_active_neg = 1,
                    },
            },
        .data_width = 16,
        .psram_trans_align = 64,
        .hsync_gpio_num = sunton8048::PIN_HSYNC,
        .vsync_gpio_num = sunton8048::PIN_VSYNC,
        .de_gpio_num = sunton8048::PIN_DE,
        .pclk_gpio_num = sunton8048::PIN_PCLK,
        .data_gpio_nums =
            {
                sunton8048::PIN_DATA[0],
                sunton8048::PIN_DATA[1],
                sunton8048::PIN_DATA[2],
                sunton8048::PIN_DATA[3],
                sunton8048::PIN_DATA[4],
                sunton8048::PIN_DATA[5],
                sunton8048::PIN_DATA[6],
                sunton8048::PIN_DATA[7],
                sunton8048::PIN_DATA[8],
                sunton8048::PIN_DATA[9],
                sunton8048::PIN_DATA[10],
                sunton8048::PIN_DATA[11],
                sunton8048::PIN_DATA[12],
                sunton8048::PIN_DATA[13],
                sunton8048::PIN_DATA[14],
                sunton8048::PIN_DATA[15],
            },
        .disp_gpio_num = GPIO_NUM_NC,
        .on_frame_trans_done = NULL,
        .user_ctx = NULL,
        .flags =
            {
                .fb_in_psram = 1,
            },
    };

    esp_err_t err = esp_lcd_new_rgb_panel(&panel_config, &_panelDrv);
    if (err != ESP_OK) {
        ESP_LOGE(LOG_TAG, "esp_lcd_new_rgb_panel failed: %s", esp_err_to_name(err));
        _panelDrv = nullptr;
        return false;
    }
    ESP_ERROR_CHECK(esp_lcd_panel_reset(_panelDrv));
    ESP_ERROR_CHECK(esp_lcd_panel_init(_panelDrv));
    ESP_LOGI(LOG_TAG, "RGB panel %ux%u @ %u Hz", sunton8048::WIDTH, sunton8048::HEIGHT, (unsigned)SUNTON8048_PCLK_HZ);
    return true;
}

bool Sunton8048Panel::initTouch() {
    // With INT not routed, the GT911 latches whichever address its INT pad
    // floats to during reset, so try both. 0x14 answered on the real board.
    const uint8_t addresses[] = {GT911_SLAVE_ADDRESS_H, GT911_SLAVE_ADDRESS_L};
    for (uint8_t address : addresses) {
        auto *touch = new TouchDrvGT911();
        touch->setPins(sunton8048::PIN_TOUCH_RST, sunton8048::PIN_TOUCH_INT);
        if (touch->begin(Wire, address, sunton8048::PIN_TOUCH_SDA, sunton8048::PIN_TOUCH_SCL)) {
            _touchDrv = touch;
            int16_t resX = 0, resY = 0;
            if (touch->getResolution(&resX, &resY) && resX > 0 && resY > 0) {
                _touchResX = resX;
                _touchResY = resY;
            }
            ESP_LOGI(LOG_TAG, "GT911 found at 0x%02x, reports %dx%d, scaling to %ux%u", address, _touchResX, _touchResY,
                     sunton8048::WIDTH, sunton8048::HEIGHT);
            return true;
        }
        delete touch;
    }
    return false;
}

void Sunton8048Panel::setBrightness(uint8_t level) {
    if (level > BRIGHTNESS_MAX)
        level = BRIGHTNESS_MAX;
    _brightness = level;
    ledcWrite(BL_PWM_CHANNEL, static_cast<uint32_t>(level) * 255 / BRIGHTNESS_MAX);
}

uint8_t Sunton8048Panel::getPoint(int16_t *x_array, int16_t *y_array, uint8_t get_point) {
    if (_touchDrv == nullptr)
        return 0;
    const uint8_t touched = _touchDrv->getPoint(x_array, y_array, get_point);
    for (uint8_t i = 0; i < touched && i < get_point; i++) {
        const int16_t rawX = x_array[i];
        const int16_t rawY = y_array[i];
        int32_t x = static_cast<int32_t>(rawX) * sunton8048::WIDTH / _touchResX;
        int32_t y = static_cast<int32_t>(rawY) * sunton8048::HEIGHT / _touchResY;
        x_array[i] = static_cast<int16_t>(constrain(x, 0, sunton8048::WIDTH - 1));
        y_array[i] = static_cast<int16_t>(constrain(y, 0, sunton8048::HEIGHT - 1));
#if SUNTON8048_TOUCH_DEBUG
        if (i == 0) {
            static uint32_t lastLog = 0;
            const uint32_t now = millis();
            if (now - lastLog >= 200) {
                lastLog = now;
                ESP_LOGI(LOG_TAG, "touch raw=(%d,%d) -> panel=(%d,%d)", rawX, rawY, x_array[0], y_array[0]);
            }
        }
#endif
    }
    return touched;
}

void Sunton8048Panel::pushColors(uint16_t x, uint16_t y, uint16_t x_end, uint16_t y_end, uint16_t *data) {
    assert(_panelDrv);
    esp_lcd_panel_draw_bitmap(_panelDrv, x, y, x_end, y_end, data);
}
