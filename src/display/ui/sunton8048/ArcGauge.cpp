#include "ArcGauge.h"

#include <cmath>

namespace ui8048 {

namespace {
constexpr float START_DEG = 150.0f;
constexpr float SWEEP_DEG = 240.0f;
constexpr float DEG2RAD = 3.14159265358979323846f / 180.0f;

float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
} // namespace

void ArcGauge::create(lv_obj_t *parent, lv_coord_t size, float minVal, float maxVal, const char *unit, const char *label,
                      Accent accent, const Palette &palette) {
    gaugeSize = size;
    minV = minVal;
    maxV = maxVal;
    accentKind = accent;
    pal = palette;

    container = makeBox(parent, size, size);
    lv_obj_add_event_cb(container, drawCb, LV_EVENT_DRAW_MAIN, this);

    const bool large = size >= 180;
    const bool medium = !large && size >= 148;
    const lv_font_t *valFont = large ? &font_mono_48 : (medium ? &font_mono_28 : &font_mono_22);
    const lv_font_t *subFont = &font_sg_12;

    valueLabel = makeLabel(container, "--", valFont, pal.fg);
    lv_obj_align(valueLabel, LV_ALIGN_CENTER, 0, large ? -8 : (medium ? -6 : -5));

    unitLabel = makeLabel(container, unit, subFont, pal.fg2);
    lv_obj_align(unitLabel, LV_ALIGN_CENTER, 0, large ? 28 : (medium ? 20 : 15));

    captionLabel = makeLabel(container, label, subFont, pal.fg2);
    lv_obj_align(captionLabel, LV_ALIGN_BOTTOM_MID, 0, large ? -4 : -2);
}

void ArcGauge::setRange(float minVal, float maxVal) {
    if (minVal != minV || maxVal != maxV) {
        minV = minVal;
        maxV = maxVal;
        if (container)
            lv_obj_invalidate(container);
    }
}

void ArcGauge::setValues(float currentVal, float targetVal, const char *valueText, const char *captionText) {
    bool dirty = false;
    if (fabsf(currentVal - curV) > 0.02f || fabsf(targetVal - tgtV) > 0.02f) {
        curV = currentVal;
        tgtV = targetVal;
        dirty = true;
    }
    setTextIfChanged(valueLabel, valueText);
    setTextIfChanged(captionLabel, captionText);
    if (dirty && container)
        lv_obj_invalidate(container);
}

void ArcGauge::applyTheme(const Palette &palette) {
    pal = palette;
    if (valueLabel)
        lv_obj_set_style_text_color(valueLabel, lv_color_hex(pal.fg), 0);
    if (unitLabel)
        lv_obj_set_style_text_color(unitLabel, lv_color_hex(pal.fg2), 0);
    if (captionLabel)
        lv_obj_set_style_text_color(captionLabel, lv_color_hex(pal.fg2), 0);
    if (container)
        lv_obj_invalidate(container);
}

void ArcGauge::drawCb(lv_event_t *e) {
    auto *self = static_cast<ArcGauge *>(lv_event_get_user_data(e));
    if (self)
        self->onDraw(lv_event_get_draw_ctx(e));
}

void ArcGauge::onDraw(lv_draw_ctx_t *drawCtx) {
    if (container == nullptr || drawCtx == nullptr)
        return;

    lv_area_t coords;
    lv_obj_get_coords(container, &coords);
    const lv_coord_t w = lv_area_get_width(&coords);
    const lv_coord_t h = lv_area_get_height(&coords);
    const lv_coord_t cx = coords.x1 + w / 2;
    const lv_coord_t cy = coords.y1 + h / 2 + 2;
    const bool large = gaugeSize >= 180;
    const bool medium = !large && gaugeSize >= 148;
    const float r = static_cast<float>(LV_MIN(w, h)) * (medium ? 0.43f : 0.41f);
    const lv_coord_t arcWidth = (large || medium) ? 6 : 5;

    // 1. 25 subtle radial scale ticks inside the arc track
    lv_draw_line_dsc_t tickDsc;
    lv_draw_line_dsc_init(&tickDsc);
    tickDsc.color = lv_color_hex(pal.tickOff);
    tickDsc.opa = LV_OPA_COVER;
    tickDsc.round_start = 1;
    tickDsc.round_end = 1;

    const float rOut = r - static_cast<float>(arcWidth) - 2.0f;
    for (int i = 0; i <= 24; i++) {
        const float deg = START_DEG + (static_cast<float>(i) / 24.0f) * SWEEP_DEG;
        const float rad = deg * DEG2RAD;
        const bool major = (i % 6) == 0;
        const float len = major ? (large ? 11.0f : (medium ? 8.0f : 7.0f)) : (large ? 6.0f : (medium ? 5.0f : 4.0f));
        const float rIn = rOut - len;
        tickDsc.width = major ? 2 : 1;
        const lv_point_t p1 = {static_cast<lv_coord_t>(lroundf(cx + rIn * cosf(rad))),
                               static_cast<lv_coord_t>(lroundf(cy + rIn * sinf(rad)))};
        const lv_point_t p2 = {static_cast<lv_coord_t>(lroundf(cx + rOut * cosf(rad))),
                               static_cast<lv_coord_t>(lroundf(cy + rOut * sinf(rad)))};
        lv_draw_line(drawCtx, &tickDsc, &p1, &p2);
    }

    // 2. Background 240-degree track arc
    lv_draw_arc_dsc_t arcDsc;
    lv_draw_arc_dsc_init(&arcDsc);
    arcDsc.color = lv_color_hex(pal.tickOff);
    arcDsc.width = arcWidth;
    arcDsc.rounded = 1;
    arcDsc.opa = LV_OPA_COVER;
    const lv_point_t center = {cx, cy};
    const uint16_t radius = static_cast<uint16_t>(lroundf(r));
    lv_draw_arc(drawCtx, &arcDsc, &center, radius, 150, 30);

    // 3. Active value arc
    const float span = maxV - minV;
    const float pct = span > 0.001f ? clamp01((curV - minV) / span) : 0.0f;
    if (pct > 0.01f) {
        const uint16_t endDeg = static_cast<uint16_t>(lroundf(START_DEG + pct * SWEEP_DEG)) % 360;
        arcDsc.color = lv_color_hex(accentKind == Accent::Copper ? pal.copper : pal.press);
        lv_draw_arc(drawCtx, &arcDsc, &center, radius, 150, endDeg);
    }

    // 4. Setpoint target notch crossing the arc rim
    if (span > 0.001f && tgtV >= minV && tgtV <= maxV) {
        const float tgtPct = clamp01((tgtV - minV) / span);
        const float rad = (START_DEG + tgtPct * SWEEP_DEG) * DEG2RAD;
        tickDsc.color = lv_color_hex(pal.fg);
        tickDsc.width = 2;
        const float r1 = r - static_cast<float>(arcWidth) - 2.0f;
        const float r2 = r + 4.0f;
        const lv_point_t p1 = {static_cast<lv_coord_t>(lroundf(cx + r1 * cosf(rad))),
                               static_cast<lv_coord_t>(lroundf(cy + r1 * sinf(rad)))};
        const lv_point_t p2 = {static_cast<lv_coord_t>(lroundf(cx + r2 * cosf(rad))),
                               static_cast<lv_coord_t>(lroundf(cy + r2 * sinf(rad)))};
        lv_draw_line(drawCtx, &tickDsc, &p1, &p2);
    }
}

} // namespace ui8048
