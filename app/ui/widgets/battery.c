#include "ui/state.h"
#include "ui/draw.h"
#include "assets/cell_outline.h"
#include <math.h>
#include <string.h>

// Rows in the liquid are parallel arcs. Each column carries the same charge
// fraction, including the last few pixels near the bottom of the cell.
void ui_battery(int cx, int cy, float amount)
{
    Color fill_ink = ui_cell_ink(ui.model->soc, ui.accent);
    enum { LIQUID_WIDTH = 28, LIQUID_HEIGHT = 47, FILL_RANGE = 44 };
    static uint32_t pixels[LIQUID_HEIGHT][LIQUID_WIDTH];
    static const lv_image_dsc_t liquid = {
        .header    = {.magic  = LV_IMAGE_HEADER_MAGIC,
                      .cf     = LV_COLOR_FORMAT_ARGB8888,
                      .w      = LIQUID_WIDTH,
                      .h      = LIQUID_HEIGHT,
                      .stride = sizeof(pixels[0])},
        .data_size = sizeof(pixels),
        .data      = (const uint8_t *)pixels,
    };
    const int x = cx - 20 + ui.offset, y = cy - 44 + ui.lift;
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init(&image);
    image.opa             = lroundf(255 * ui.visibility);
    static int last_level = -1;
    static Color last_ink;
    int level_key = lroundf(amount * FILL_RANGE * 64);
    bool animated = ui.pulse > 0.01f;
    if (ui.model->live.valid && amount > 0 && (animated || last_level != level_key || last_ink != fill_ink)) {
        last_level          = animated ? -1 : level_key;
        last_ink            = fill_ink;
        const float level   = FILL_RANGE * fminf(amount, 1);
        const float surface = FILL_RANGE - level;
        const float phase   = (ui.model->now % 1450) / 1450.f;
        float shine         = animated ? ui.pulse * 0.45f * sinf(3.14159f * phase) : 0;
        Color colors[FILL_RANGE];
        for (int row = 0; row < FILL_RANGE; ++row) {
            float depth = row + 1 - surface;
            Color color = ui_mix(fill_ink, 0x04162b, 0.44f * fmaxf(0, depth) / level);
            if (animated && level > 6) {
                float distance = fabsf(depth - level * (1 - phase));
                color          = ui_mix(color, ui.theme.text, shine * fmaxf(0, 1 - distance / 2));
            }
            colors[row] = color;
        }
        memset(pixels, 0, sizeof(pixels));
        for (int col = 0; col < LIQUID_WIDTH; ++col) {
            const float u     = (col - 13.5f) / 13.5f;
            const float curve = 3 * (1 - u * u);
            float wave        = animated ? ui.pulse * sinf(6.283185f * phase + 3 * u) * fminf(1, surface) : 0;
            const float top = fmaxf(curve, surface + wave + curve), bottom = FILL_RANGE + curve;
            const int shift = (int)curve;
            for (int ypix = (int)top; ypix < bottom; ++ypix) {
                // Blend the fractional row at each end of the column.
                int row = ypix - shift;
                if (row >= FILL_RANGE) row = FILL_RANGE - 1;
                uint32_t alpha = 255;
                if (ypix == (int)top || ypix == (int)bottom) {
                    float coverage = fminf(bottom, ypix + 1) - fmaxf(top, ypix);
                    alpha          = lroundf(255 * coverage);
                }
                pixels[ypix][col] = (alpha << 24) | colors[row];
            }
        }
    }
    if (ui.model->live.valid && amount > 0) {
        image.src      = &liquid;
        lv_area_t fill = {x + 6, y + 24, x + 33, y + 70};
        lv_draw_image(ui.layer, &image, &fill);
    }
    image.src = &cell_outline;
    if (!ui.skip_boot && ui.model->now < 360) image.opa = lroundf(255 * ui_ease(ui.model->now / 360.f));
    lv_area_t bounds = {x, y, x + 39, y + 87};
    lv_draw_image(ui.layer, &image, &bounds);
}

void ui_gauge(float reveal)
{
    int cx = ui.portrait ? 67 - lroundf(36 * reveal) : 41 - lroundf(16 * reveal);
    int cy = ui.portrait ? 120 - lroundf(36 * reveal) : 67;
    ui_battery(cx, cy, ui.level);
    float fade = ui_ease(2 * reveal - 1);
    if (fade == 0) return;
    int x = (ui.portrait ? 90 : 81) + lroundf(10 * (1 - fade));
    Color ink =
        ui_mix(ui.theme.bg, ui.model->live.valid ? ui_cell_ink(ui.model->soc, ui.theme.text) : ui.theme.text, fade);
    int percent = ui.percent;
    if (!ui.portrait) cy -= 13;
    if (ui.model->live.valid) {
        float t       = ui_ease((ui.model->now - ui.roll_at) / 180.f);
        int direction = percent > ui.previous_percent ? 1 : -1;
        if (t < 1)
            ui_text(x, cy - 6 - direction * lroundf(9 * t), CENTER, ui.previous_percent == 100 ? 24 : 32,
                    ui_mix(ink, ui.theme.bg, t), "%d", ui.previous_percent);
        ui_text(x, cy - 6 + direction * lroundf(9 * (1 - t)), CENTER, percent == 100 ? 24 : 32,
                ui_mix(ui.theme.bg, ink, t), "%d", percent);
    } else
        ui_text(x, cy - 6, CENTER, 24, ink, "--");
    if (ui.model->live.valid)
        ui_text(x, cy + 17, CENTER, 16, ui_mix(ui.theme.bg, ui_cell_ink(ui.model->soc, ui.accent), fade), "%%");
    if (ui.model->status == CHARGE) {
        int rise = lroundf(5 * ui.flash);
        ui_text(x + 20, cy + 16 + rise, CENTER, 14, ui.accent, LV_SYMBOL_CHARGE);
    } else if (ui.model->gauge.full && ui.model->live.valid) {
        float t  = ui_ease((ui.model->now - ui.model->completed_at) / 500.f);
        int left = x + 13, y = cy + 17;
        float first = fminf(1, 3 * t), second = fmaxf(0, 1.5f * t - 0.5f);
        ui_line(left, y, left + lroundf(first * 4), y + lroundf(first * 4), 2, ui.theme.in);
        if (second > 0)
            ui_line(left + 4, y + 4, left + 4 + lroundf(8 * second), y + 4 - lroundf(9 * second), 2, ui.theme.in);
    }
}
