#pragma once

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(font_sg_12);
LV_FONT_DECLARE(font_sg_14);
LV_FONT_DECLARE(font_sg_16);
LV_FONT_DECLARE(font_sg_22);
LV_FONT_DECLARE(font_sg_30);

LV_FONT_DECLARE(font_mono_12);
LV_FONT_DECLARE(font_mono_16);
LV_FONT_DECLARE(font_mono_22);
LV_FONT_DECLARE(font_mono_28);
LV_FONT_DECLARE(font_mono_36);
LV_FONT_DECLARE(font_mono_48);
LV_FONT_DECLARE(font_mono_72);
LV_FONT_DECLARE(font_mono_112);

LV_FONT_DECLARE(font_icons_26);
LV_FONT_DECLARE(font_icons_15);

#ifdef __cplusplus
}
#endif

// UTF-8 encoded Lucide icon codepoints (26px rail set + 15px inline/status set)
namespace ui8048::icons {
// 26px navigation rail icons
constexpr const char *BREW = "\xEE\x82\x96";     // U+E096 coffee
constexpr const char *PROFILES = "\xEE\x8A\xA5"; // U+E2A5 chart-line
constexpr const char *STEAM = "\xEE\x86\xB0";    // U+E1B0 wind
constexpr const char *WATER = "\xEE\x82\xB4";    // U+E0B4 droplet
constexpr const char *GRIND = "\xEE\x8E\x8F";    // U+E38F bean
constexpr const char *INFO = "\xEE\x83\xB9";     // U+E0F9 info
constexpr const char *POWER = "\xEE\x85\x80";    // U+E140 power

// 15px inline button / status bar icons
constexpr const char *PLAY = "\xEE\x84\xBC";      // U+E13C play
constexpr const char *STOP = "\xEE\x85\xA7";      // U+E167 square
constexpr const char *CHECK = "\xEE\x81\xAC";     // U+E06C check
constexpr const char *CHEVRON_R = "\xEE\x81\xAF"; // U+E06F chevron-right
constexpr const char *WIFI_ON = "\xEE\x86\xAE";           // U+E1AE wifi
constexpr const char *WIFI_DISCONNECTED = "\xEE\x86\xAF"; // U+E1AF wifi-off
constexpr const char *LINK = "\xEE\x84\x83";      // U+E103 link-2
constexpr const char *UNLINK = "\xEE\x86\x9D";    // U+E19D unlink-2
constexpr const char *WARN = "\xEE\x86\x93";      // U+E193 triangle-alert
constexpr const char *SCALE = "\xEE\x88\x92";     // U+E212 scale
constexpr const char *UPDATE = "\xEE\x85\x85";    // U+E145 refresh-cw
constexpr const char *BT = "\xEE\x81\x9C";        // U+E05C bluetooth
constexpr const char *SUN = "\xEE\x85\xB8";       // U+E178 sun
constexpr const char *MOON = "\xEE\x84\x9E";      // U+E11E moon
constexpr const char *TRASH = "\xEE\x86\x8E";     // U+E18E trash-2
constexpr const char *DOWNLOAD = "\xEE\x82\xB2";  // U+E0B2 download
} // namespace ui8048::icons
