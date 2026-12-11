#pragma once

#include <display/ui/sunton8048/Theme8048.h>
#include <lvgl.h>

namespace ui8048 {

// 240-degree precision arc gauge with 25 radial ticks, active value arc,
// outer setpoint notch, and centered mono value + unit + caption.
class ArcGauge {
  public:
    enum class Accent { Copper, Press };

    void create(lv_obj_t *parent, lv_coord_t size, float minVal, float maxVal, const char *unit, const char *label,
                Accent accent, const Palette &palette);
    void setValues(float currentVal, float targetVal, const char *valueText, const char *captionText);
    void setRange(float minVal, float maxVal);
    void applyTheme(const Palette &palette);
    lv_obj_t *root() const { return container; }

  private:
    static void drawCb(lv_event_t *e);
    void onDraw(lv_draw_ctx_t *drawCtx);

    lv_obj_t *container = nullptr;
    lv_obj_t *valueLabel = nullptr;
    lv_obj_t *unitLabel = nullptr;
    lv_obj_t *captionLabel = nullptr;

    lv_coord_t gaugeSize = 136;
    float minV = 0.0f;
    float maxV = 100.0f;
    float curV = 0.0f;
    float tgtV = 0.0f;
    Accent accentKind = Accent::Copper;
    Palette pal = PALETTE_DARK;
};

} // namespace ui8048
